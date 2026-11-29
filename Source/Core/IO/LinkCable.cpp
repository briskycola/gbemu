#include "Core/IO/LinkCable.hpp"
#include "Core/IO/Serial.hpp"
#include <algorithm>

int64_t LinkCable::difference(uint64_t measuredClock, uint64_t referenceClock)
{
    return static_cast<int64_t>(measuredClock - referenceClock);
}

// Plugging in and unplugging. Messages from before don't count any more, and
// the other side is told whether a game is running here.
void LinkCable::connected()
{
    outbox.clear();
    isConnected = true;
    peerRunning = false;
    forgetGames();
    sendState();
}

void LinkCable::disconnected()
{
    isConnected = false;
    peerRunning = false;
    forgetGames();
    outbox.clear();
}

// Switching the Game Boy at this end on (or resetting it). Each start has its
// own session number, so a transfer meant for the game before isn't answered
// by this one.
void LinkCable::gameStarted()
{
    session++;
    running = true;
    clock = 0;
    forgetGames();
    // A new game isn't the one that started the last transfer
    hasReply = false;
    sendState();
}

void LinkCable::gameStopped()
{
    if (!running) return;
    running = false;
    forgetGames();
    hasReply = false;
    sendState();
}

// Either game changed or left, so nothing from before counts any more. A
// transfer still waiting ends as it would with no cable.
void LinkCable::forgetGames()
{
    if (waiting) endWait(io::SERIAL_DISCONNECTED_BYTE);
    incomingPending = false;
    hasPrevious = false;
    answered = false;
    anchored = false;
    exchanged = false;
}

// The serial port finds the byte when it next polls the cable
void LinkCable::endWait(uint8_t byte)
{
    waiting = false;
    hasReply = true;
    reply = byte;
}

void LinkCable::sendState()
{
    if (!isConnected) return;
    outbox.push_back(LinkMessage::state(running, session));
}

void LinkCable::sendClock()
{
    if (!isConnected) return;
    outbox.push_back(LinkMessage::clock(clock));
}

std::vector<LinkMessage> LinkCable::takeOutgoing()
{
    std::vector<LinkMessage> messages;
    messages.swap(outbox);
    return messages;
}

// A message from the other side. It can arrive at any moment between frames,
// so it is only noted here. The game sees the result when the serial port next
// polls the cable. Nothing in it is trusted.
bool LinkCable::receive(const LinkMessage &message)
{
    if (!isConnected) return true;
    switch (message.getType())
    {
        case LinkMessageType::State:
            forgetGames();
            peerRunning = message.isRunning();
            peerSession = message.getSession();
            peerClock = 0;
            return true;

        case LinkMessageType::Transfer:
            if (message.getDuration() < linkcable::MIN_DURATION || message.getDuration() > linkcable::MAX_DURATION)
                return false;
            // Meant for a game that was closed or reset meanwhile. The State
            // we sent then ends the other side's wait.
            if (!hasPartner() || message.getSession() != session) return true;
            // The other game can't start a second one before the first is answered
            if (incomingPending) return false;
            peerClock = message.getTime();
            incomingPending = true;
            incoming = IncomingTransfer(message, dueTime(message.getTime()));
            return true;

        case LinkMessageType::Reply:
            // A reply to a transfer that already ended, when a game changed
            if (!waiting || message.getSequence() != sequence) return true;
            // The slave's byte. The serial port shifts it in from here on.
            // https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff01--sb-serial-transfer-data
            endWait(message.getByte());
            peerClock = message.getTime();
            if (!message.isArmed()) return true;
            if (message.isAnchor()) setAnchor(transferTime, message.getTime());
            exchanged = true;
            lastExchange = clock;
            return true;

        case LinkMessageType::Clock:
            if (peerRunning) peerClock = message.getTime();
            return true;

        default:
            return true;
    }
}

void LinkCable::setAnchor(uint64_t ours, uint64_t theirs)
{
    anchored = true;
    anchorClock = ours;
    anchorPeerClock = theirs;
}

// When to answer a transfer the other game started at peerTime: at the same
// moment on our clock, or now if we are past it.
//
// Transfers are also kept as far apart as the other game made them. Masters
// delay after each transfer so that the slave can set SC bit 7 again before
// the next. If that delay got lost, the slave would miss bytes.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#delays-and-synchronization
uint64_t LinkCable::dueTime(uint64_t peerTime) const
{
    if (!inUse()) return clock;
    int64_t clocksUntilDue = difference(anchorClock + (peerTime - anchorPeerClock), clock);
    if (hasPrevious) clocksUntilDue = std::max(clocksUntilDue, difference(previous.getDue() + (peerTime - previous.getTime()), clock));
    return clock + static_cast<uint64_t>(std::clamp<int64_t>(clocksUntilDue, 0, linkcable::MAX_CATCH_UP));
}

// The side that is behind is never held back, and a side that must answer a
// transfer isn't either, so the two can't end up waiting for each other
bool LinkCable::tooFarAhead() const
{
    if (!inUse() || incomingPending) return false;
    return difference(clock - anchorClock, peerClock - anchorPeerClock) > linkcable::MAX_AHEAD;
}

bool LinkCable::takeAnswered()
{
    const bool wasAnswered = answered;
    answered = false;
    return wasAnswered;
}

// The master's game wrote SC = $81. Its byte goes out, and emulation stops
// before the next instruction until tryToGetReply() has the slave's byte.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff02--sc-serial-transfer-control
void LinkCable::beginTransfer(uint8_t byte, uint32_t duration)
{
    // Nobody to ask, so don't wait for an answer
    if (!hasPartner())
    {
        endWait(io::SERIAL_DISCONNECTED_BYTE);
        return;
    }

    hasReply = false;
    waiting = true;
    transferTime = clock;
    sequence++;
    outbox.push_back(LinkMessage::transfer(peerSession, sequence, clock, duration, byte));
}

bool LinkCable::tryToGetReply(uint8_t &byte)
{
    if (!hasReply) return false;
    hasReply = false;
    byte = reply;
    return true;
}

bool LinkCable::tryToGetIncoming(IncomingTransfer &transfer)
{
    // While we wait for a reply our clock stands still, so answer at once.
    // Otherwise two games clocking the cable would wait for each other. Games
    // do this when both look for a partner, by taking turns at being master.
    if (!incomingPending || (!waiting && difference(incoming.getDue(), clock) > 0)) return false;
    incomingPending = false;
    transfer = incoming;
    return true;
}

// Answers a transfer with the slave's byte. armed means its game had set SC
// bit 7 with the external clock chosen. Only such exchanges count as the cable
// being in use.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#external-clock
void LinkCable::answer(const IncomingTransfer &transfer, uint8_t byte, bool armed)
{
    bool anchor = false;
    if (armed)
    {
        // The first byte after a while lines the clocks up again
        if (!inUse())
        {
            setAnchor(clock, transfer.getTime());
            anchor = true;
        }
        exchanged = true;
        lastExchange = clock;
        hasPrevious = true;
        previous = transfer;
        previous.setDue(clock);
    }
    answered = true;
    outbox.push_back(LinkMessage::reply(transfer.getSequence(), clock, byte, armed, anchor));
}

IncomingTransfer::IncomingTransfer(const LinkMessage &message, uint64_t due) :
    sequence(message.getSequence()),
    time(message.getTime()),
    due(due),
    duration(message.getDuration()),
    byte(message.getByte())
{}

LinkMessage::LinkMessage(LinkMessageType type) :
    type(type)
{}

LinkMessage LinkMessage::hello()
{
    return LinkMessage(LinkMessageType::Hello);
}

LinkMessage LinkMessage::state(bool running, uint32_t session)
{
    LinkMessage message(LinkMessageType::State);
    message.running = running;
    message.session = session;
    return message;
}

LinkMessage LinkMessage::transfer(uint32_t session, uint32_t sequence, uint64_t time, uint32_t duration,
                                  uint8_t byte)
{
    LinkMessage message(LinkMessageType::Transfer);
    message.session = session;
    message.sequence = sequence;
    message.time = time;
    message.duration = duration;
    message.byte = byte;
    return message;
}

LinkMessage LinkMessage::reply(uint32_t sequence, uint64_t time, uint8_t byte, bool armed, bool anchor)
{
    LinkMessage message(LinkMessageType::Reply);
    message.sequence = sequence;
    message.time = time;
    message.byte = byte;
    message.armed = armed;
    message.anchor = anchor;
    return message;
}

LinkMessage LinkMessage::clock(uint64_t time)
{
    LinkMessage message(LinkMessageType::Clock);
    message.time = time;
    return message;
}

LinkMessage LinkMessage::pause(bool paused)
{
    LinkMessage message(LinkMessageType::Pause);
    message.paused = paused;
    return message;
}

LinkMessage LinkMessage::bye()
{
    return LinkMessage(LinkMessageType::Bye);
}

void LinkMessage::writeBigEndian(std::vector<uint8_t> &destination, uint64_t value, size_t bytes)
{
    while (bytes-- > 0) destination.push_back(static_cast<uint8_t>(value >> (8 * bytes)));
}

bool LinkMessage::tryToGetFieldBytes(uint8_t type, size_t &bytes)
{
    switch (static_cast<LinkMessageType>(type))
    {
        case LinkMessageType::Hello: bytes = linkcable::HELLO_BYTES; return true;
        case LinkMessageType::State: bytes = linkcable::STATE_BYTES; return true;
        case LinkMessageType::Transfer: bytes = linkcable::TRANSFER_BYTES; return true;
        case LinkMessageType::Reply: bytes = linkcable::REPLY_BYTES; return true;
        case LinkMessageType::Clock: bytes = linkcable::CLOCK_BYTES; return true;
        case LinkMessageType::Pause: bytes = linkcable::PAUSE_BYTES; return true;
        case LinkMessageType::Bye: bytes = linkcable::BYE_BYTES; return true;
        default: return false;
    }
}

std::vector<uint8_t> LinkMessage::encode() const
{
    std::vector<uint8_t> encoded;
    size_t fieldBytes = 0;
    if (!tryToGetFieldBytes(static_cast<uint8_t>(type), fieldBytes)) return encoded;

    writeBigEndian(encoded, linkcable::TYPE_BYTES + fieldBytes, linkcable::LENGTH_BYTES);
    writeBigEndian(encoded, static_cast<uint8_t>(type), linkcable::TYPE_BYTES);
    switch (type)
    {
        case LinkMessageType::Hello:
            writeBigEndian(encoded, linkcable::MAGIC, 4);
            writeBigEndian(encoded, linkcable::VERSION, 1);
            break;
        case LinkMessageType::State:
            writeBigEndian(encoded, running, 1);
            writeBigEndian(encoded, session, 4);
            break;
        case LinkMessageType::Transfer:
            writeBigEndian(encoded, session, 4);
            writeBigEndian(encoded, sequence, 4);
            writeBigEndian(encoded, time, 8);
            writeBigEndian(encoded, duration, 4);
            writeBigEndian(encoded, byte, 1);
            break;
        case LinkMessageType::Reply:
            writeBigEndian(encoded, sequence, 4);
            writeBigEndian(encoded, time, 8);
            writeBigEndian(encoded, byte, 1);
            writeBigEndian(encoded, armed, 1);
            writeBigEndian(encoded, anchor, 1);
            break;
        case LinkMessageType::Clock:
            writeBigEndian(encoded, time, 8);
            break;
        case LinkMessageType::Pause:
            writeBigEndian(encoded, paused, 1);
            break;
        case LinkMessageType::Bye:
            break;
    }
    return encoded;
}

uint64_t LinkDecoder::readBigEndian(size_t &offset, size_t bytes) const
{
    uint64_t value = 0;
    while (bytes-- > 0) value = value << 8 | buffer.at(offset++);
    return value;
}

void LinkDecoder::add(const uint8_t *bytes, size_t count)
{
    if (!invalid) buffer.insert(buffer.end(), bytes, bytes + count);
}

// Each type has one fixed size, so any other length is refused before waiting
// for that many bytes. A sender can't make the buffer grow without limit.
bool LinkDecoder::tryToGetMessage(LinkMessage &message)
{
    // The length and the type come first
    if (invalid || buffer.size() < linkcable::LENGTH_BYTES + linkcable::TYPE_BYTES) return false;

    size_t offset = 0;
    const size_t length = static_cast<size_t>(readBigEndian(offset, linkcable::LENGTH_BYTES));
    const uint8_t type = static_cast<uint8_t>(readBigEndian(offset, linkcable::TYPE_BYTES));
    size_t fieldBytes = 0;
    if (!LinkMessage::tryToGetFieldBytes(type, fieldBytes) || length != linkcable::TYPE_BYTES + fieldBytes)
    {
        invalid = true;
        return false;
    }
    if (buffer.size() < linkcable::LENGTH_BYTES + length) return false;

    // The fields are read one by one, in the order they were written
    switch (static_cast<LinkMessageType>(type))
    {
        case LinkMessageType::Hello:
        {
            const bool magic = readBigEndian(offset, 4) == linkcable::MAGIC;
            const bool version = readBigEndian(offset, 1) == linkcable::VERSION;
            invalid = !magic || !version;
            if (invalid) return false;
            message = LinkMessage::hello();
            break;
        }
        case LinkMessageType::State:
        {
            const bool running = readBigEndian(offset, 1) != 0;
            const uint32_t session = static_cast<uint32_t>(readBigEndian(offset, 4));
            message = LinkMessage::state(running, session);
            break;
        }
        case LinkMessageType::Transfer:
        {
            const uint32_t session = static_cast<uint32_t>(readBigEndian(offset, 4));
            const uint32_t sequence = static_cast<uint32_t>(readBigEndian(offset, 4));
            const uint64_t time = readBigEndian(offset, 8);
            const uint32_t duration = static_cast<uint32_t>(readBigEndian(offset, 4));
            const uint8_t byte = static_cast<uint8_t>(readBigEndian(offset, 1));
            message = LinkMessage::transfer(session, sequence, time, duration, byte);
            break;
        }
        case LinkMessageType::Reply:
        {
            const uint32_t sequence = static_cast<uint32_t>(readBigEndian(offset, 4));
            const uint64_t time = readBigEndian(offset, 8);
            const uint8_t byte = static_cast<uint8_t>(readBigEndian(offset, 1));
            const bool armed = readBigEndian(offset, 1) != 0;
            const bool anchor = readBigEndian(offset, 1) != 0;
            message = LinkMessage::reply(sequence, time, byte, armed, anchor);
            break;
        }
        case LinkMessageType::Clock: message = LinkMessage::clock(readBigEndian(offset, 8)); break;
        case LinkMessageType::Pause: message = LinkMessage::pause(readBigEndian(offset, 1) != 0); break;
        case LinkMessageType::Bye: message = LinkMessage::bye(); break;
    }
    buffer.erase(buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(offset));
    return true;
}
