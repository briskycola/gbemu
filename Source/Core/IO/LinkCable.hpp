// How the link cable works
//
// On the hardware, two Game Boys swap one byte at a time. The one on the
// internal clock (the master, SC = $81) decides when, and the one on the
// external clock (the slave, SC = $80) follows. Each clock moves one bit out of
// both SB registers at once, so after 8 clocks they have traded bytes.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff02--sc-serial-transfer-control
//
// Here the two Game Boys are separate programs, and a byte takes far longer to
// cross the network than the 1 ms (or less) a transfer lasts. So a transfer is:
//
//   master                                   slave
//   game writes SC = $81
//   Transfer (SB, time)  ----------------->  runs up to the same time
//   stands still                             takes its SB
//   goes on              <-----------------  Reply (SB)
//   shifts the bits in over 8 clocks         one transfer duration later:
//   SC bit 7 clears, serial interrupt        SB, SC bit 7, serial interrupt
//
// Emulated time stops while the master waits, so its game can't tell that
// there is a network. The window keeps working: Emulator::runFrame() returns
// WaitingForLink instead of blocking.
//
// Serial emulates SB and SC. Everything the cable does is here: what to send,
// when to answer, and what the messages look like as bytes. TcpLinkCable
// (frontend) only carries those bytes, since the core doesn't use Qt.

#pragma once

#include "Core/Common/Common.hpp"
#include "Core/Video/PPU.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace linkcable
{
    // How long 8 bits take at the fastest internal clock (524288 Hz: CGB fast
    // clock in double speed) and at the slowest (8192 Hz). 4194304 / 524288 * 8
    // is 64 clocks, and 4194304 / 8192 * 8 is 4096.
    // https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#internal-clock
    static constexpr uint32_t MIN_DURATION = 64;
    static constexpr uint32_t MAX_DURATION = 4096;

    // The cable is in use until the games exchange no byte for a second
    static constexpr uint64_t IN_USE_CLOCKS = common::GAMEBOY_CLOCK_RATE;
    // Unplugging this soon after a byte may damage a save
    static constexpr uint64_t RECENT_CLOCKS = 5ull * common::GAMEBOY_CLOCK_RATE;

    // How far a game may get ahead of the other while the cable is in use.
    // More hides more network latency; less keeps the games closer together.
    static constexpr int64_t MAX_AHEAD = 3 * ppu::CLOCKS_PER_FRAME;
    // How far a game may be made to run ahead to answer a transfer
    static constexpr int64_t MAX_CATCH_UP = 4 * ppu::CLOCKS_PER_FRAME;

    // The first bytes of Hello, and the version both sides must speak
    static constexpr uint32_t MAGIC  = 0x47424C4B; // "GBLK"
    static constexpr uint8_t VERSION = 1;

    // The sizes of a message's length and type, and of each type's fields
    static constexpr size_t LENGTH_BYTES   = 2;
    static constexpr size_t TYPE_BYTES     = 1;
    static constexpr size_t HELLO_BYTES    = 5;
    static constexpr size_t STATE_BYTES    = 5;
    static constexpr size_t TRANSFER_BYTES = 21;
    static constexpr size_t REPLY_BYTES    = 15;
    static constexpr size_t CLOCK_BYTES    = 8;
    static constexpr size_t PAUSE_BYTES    = 1;
    static constexpr size_t BYE_BYTES      = 0;
}

// What two linked copies of bitrex tell each other
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html
enum class LinkMessageType : uint8_t
{
    Hello    = 1, // The first message each side sends
    State    = 2, // Whether a game is running, and which session it is
    Transfer = 3, // The game clocking the cable sends a byte
    Reply    = 4, // The byte the other game sends back
    Clock    = 5, // How far the sender has run. Also shows it's still there.
    Pause    = 6, // Both players pause or resume
    Bye      = 7, // The player disconnected
};

// The messages two linked copies of bitrex send each other, and how they become bytes.
// Each is a 2-byte length, a type byte and that type's fields, all big endian.
// The length counts the type and the fields.
//
// For example, a Transfer of the byte $A5 in hexadecimal:
//
//   00 16                    length: 22 bytes follow
//   03                       type: Transfer
//   00 00 00 01              session
//   00 00 00 07              sequence
//   00 00 00 00 00 01 12 50  time
//   00 00 10 00              duration: 4096 clocks, at 8192 Hz
//   A5                       SB
//
// The real cable has no messages, only a clock line and a data line each way.
// Everything but the byte is here to make up for the network in between.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html
//
// The fields are every type's, and each type uses only some of them.
class LinkMessage
{
    private:
        LinkMessageType type = LinkMessageType::Clock;
        uint32_t session = 0;  // State: the sender's. Transfer: the one it is meant for.
        uint32_t sequence = 0; // Transfer and Reply: pairs them up
        uint64_t time = 0;     // Transfer, Reply and Clock: the sender's clock
        uint32_t duration = 0; // Transfer: how many clocks its 8 bits take
        uint8_t byte = 0;      // Transfer and Reply: SB
        bool running = false;  // State
        bool armed = false;    // Reply: the game was ready for the byte
        bool anchor = false;   // Reply: both clocks are lined up from here on
        bool paused = false;   // Pause

        explicit LinkMessage(LinkMessageType type);

        // Adds the low bytes of a value, the highest first
        static void writeBigEndian(std::vector<uint8_t> &destination, uint64_t value, size_t bytes);

    public:
        LinkMessage() = default;

        // One function makes each type of message, from the fields it has
        static LinkMessage hello();
        static LinkMessage state(bool running, uint32_t session);
        static LinkMessage transfer(uint32_t session, uint32_t sequence, uint64_t time, uint32_t duration,
                                    uint8_t byte);
        static LinkMessage reply(uint32_t sequence, uint64_t time, uint8_t byte, bool armed, bool anchor);
        static LinkMessage clock(uint64_t time);
        static LinkMessage pause(bool paused);
        static LinkMessage bye();

        LinkMessageType getType() const { return type; }
        uint32_t getSession() const { return session; }
        uint32_t getSequence() const { return sequence; }
        uint64_t getTime() const { return time; }
        uint32_t getDuration() const { return duration; }
        uint8_t getByte() const { return byte; }
        bool isRunning() const { return running; }
        bool isArmed() const { return armed; }
        bool isAnchor() const { return anchor; }
        bool isPaused() const { return paused; }

        // The size of a type's fields. Returns whether there is such a type.
        static bool tryToGetFieldBytes(uint8_t type, size_t &bytes);

        std::vector<uint8_t> encode() const;
};

// Turns received bytes back into messages. TCP doesn't keep messages apart, so
// bytes may arrive with only part of a message, or with several.
class LinkDecoder
{
    private:
        std::vector<uint8_t> buffer;
        bool invalid = false;

        // Reads what LinkMessage::writeBigEndian() added, from offset on, and
        // moves offset past it
        uint64_t readBigEndian(size_t &offset, size_t bytes) const;

    public:
        void add(const uint8_t *bytes, size_t count);

        // Takes the next whole message. Returns whether there is one.
        bool tryToGetMessage(LinkMessage &message);

        // The other side sent something that isn't a message. Nothing after
        // that can be trusted.
        bool failed() const { return invalid; }
};

// A byte the other game is sending. It clocks the cable, so this Game Boy is
// the slave and has to answer with its own byte once the time has come.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#external-clock
class IncomingTransfer
{
    private:
        uint32_t sequence = 0; // Pairs the answer up with the transfer
        uint64_t time = 0;     // When it started, on the other side's clock
        uint64_t due = 0;      // When to answer it, on ours
        uint32_t duration = 0; // How many clocks its 8 bits take
        uint8_t byte = 0;      // The other game's SB

    public:
        IncomingTransfer() = default;
        // What a Transfer message says
        IncomingTransfer(const LinkMessage &message, uint64_t due);

        uint32_t getSequence() const { return sequence; }
        uint64_t getTime() const { return time; }
        uint64_t getDue() const { return due; }
        uint32_t getDuration() const { return duration; }
        uint8_t getByte() const { return byte; }

        // It was answered at this time, which may be later than it was due
        void setDue(uint64_t value) { due = value; }
};

// One end of a link cable to another bitrex. It knows nothing about sockets:
// messages to send are collected in an outbox, and received ones are handed to
// receive(). It outlives the games, so a ROM can be opened, reset or closed
// while the cable stays connected.
//
// Times are in clocks of the 4.194304 MHz system clock (real time, not CPU
// speed) since the game started. Each side has its own clock. The first byte
// two games exchange lines the clocks up (the anchor).
class LinkCable
{
    private:
        std::vector<LinkMessage> outbox;

        bool isConnected = false;
        bool running = false;
        uint32_t session = 0;
        uint64_t clock = 0;

        bool peerRunning = false;
        uint32_t peerSession = 0;
        uint64_t peerClock = 0;

        // Our transfer
        uint32_t sequence = 0;
        uint64_t transferTime = 0;
        bool waiting = false;
        bool hasReply = false;
        uint8_t reply = 0;

        // Theirs
        bool incomingPending = false;
        IncomingTransfer incoming;
        // The last one answered, if any
        bool hasPrevious = false;
        IncomingTransfer previous;
        bool answered = false;

        // The moments on both clocks that line up
        bool anchored = false;
        uint64_t anchorClock = 0;
        uint64_t anchorPeerClock = 0;

        bool exchanged = false;
        uint64_t lastExchange = 0;

        bool exchangedWithin(uint64_t clocks) const { return exchanged && clock - lastExchange <= clocks; }
        uint64_t dueTime(uint64_t peerTime) const;
        void setAnchor(uint64_t ours, uint64_t theirs);
        void forgetGames();
        void sendState();
        void endWait(uint8_t byte);

        // How far measuredClock is past referenceClock, negative if it is
        // behind. Going through the difference stays well defined whatever
        // times the other side sends.
        static int64_t difference(uint64_t measuredClock, uint64_t referenceClock);

    public:
        // For the network

        void connected();
        void disconnected();
        // False if the message makes no sense, and the other side can't be trusted
        bool receive(const LinkMessage &message);
        // The messages to send since the last call
        std::vector<LinkMessage> takeOutgoing();
        void sendClock();

        // For the window

        void gameStarted();
        void gameStopped();
        bool hasPartner() const { return isConnected && running && peerRunning; }
        bool inUse() const { return hasPartner() && anchored && exchangedWithin(linkcable::IN_USE_CLOCKS); }
        bool exchangedRecently() const { return hasPartner() && exchangedWithin(linkcable::RECENT_CLOCKS); }
        // The other game waits for us to answer, so run even if no frame is due
        bool hasIncoming() const { return incomingPending; }

        // For the emulator

        void setClock(uint64_t now) { clock = now; }
        bool waitingForReply() const { return waiting; }
        // Our game has to let the other one catch up
        bool tooFarAhead() const;
        // Whether a transfer was answered since the last call
        bool takeAnswered();

        // For the serial port

        void beginTransfer(uint8_t byte, uint32_t duration);
        // Takes the other game's byte. Returns whether there is one.
        bool tryToGetReply(uint8_t &byte);
        // Takes the other game's transfer, once it is time to answer it with
        // answer(). Returns whether there is one.
        bool tryToGetIncoming(IncomingTransfer &transfer);
        void answer(const IncomingTransfer &transfer, uint8_t byte, bool armed);
};
