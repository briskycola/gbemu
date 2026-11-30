#include "LinkCableTest.hpp"
#include "Core/Emulator.hpp"
#include "LinkTestPlayer.hpp"
#include "LinkTestPrograms.hpp"
#include "LinkTestWire.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

void LinkCableTest::check(bool condition, const char *what)
{
    std::printf("%s  %s\n", condition ? "pass" : "FAIL", what);
    if (!condition) ++failures;
}

// SB and SC, as both master and slave, at the DMG clock
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff01--sb-serial-transfer-data
void LinkCableTest::testExchange()
{
    LinkTestWire wire;
    wire.start(LinkTestPrograms::sender(0x10, 50, 0x81, link_test::PAUSE), LinkTestPrograms::receiver(0x90));
    wire.run(600);
    check(wire.exchanged(50, 0x10, 0x90), "both games receive the other's bytes, with interrupts");
    check(wire.isValid(), "every message is valid");

    for (const int latency : {1, 5, 30})
    {
        LinkTestWire slow(latency);
        slow.start(LinkTestPrograms::sender(0x10, 50, 0x81, link_test::PAUSE), LinkTestPrograms::receiver(0x90));
        slow.run(400 + 110 * latency);
        check(slow.exchanged(50, 0x10, 0x90), "nothing is lost with latency");
    }

    LinkTestWire uneven(2);
    uneven.setSlowness(7);
    uneven.start(LinkTestPrograms::sender(0x10, 50, 0x81, link_test::PAUSE), LinkTestPrograms::receiver(0x90));
    uneven.run(3000);
    check(uneven.exchanged(50, 0x10, 0x90), "nothing is lost when one side is slower");

    // Either end can clock the cable
    LinkTestWire swapped(1);
    swapped.setReceiverSide(0);
    swapped.start(LinkTestPrograms::receiver(0x90), LinkTestPrograms::sender(0x10, 20, 0x81, link_test::PAUSE));
    swapped.run(500);
    check(swapped.exchanged(20, 0x90, 0x10), "the other side can clock the cable");
}

// The CGB clocks
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#internal-clock
void LinkCableTest::testColor()
{
    LinkTestWire wire(1);
    wire.start(LinkTestPrograms::sender(0x10, 50, 0x83, link_test::PAUSE), LinkTestPrograms::receiver(0x90), true);
    wire.run(600);
    check(wire.exchanged(50, 0x10, 0x90), "the Game Boy Color's fast clock works");

    // Arm KEY1 and STOP first, so the sender runs at double speed
    std::vector<uint8_t> fast = {0x3E, 0x01, 0xE0, 0x4D, 0x10, 0x00};
    const std::vector<uint8_t> send = LinkTestPrograms::sender(0x10, 50, 0x83, 8);
    fast.insert(fast.end(), send.begin(), send.end());
    LinkTestWire doubled(1);
    doubled.start(fast, LinkTestPrograms::receiver(0x90), true);
    doubled.run(600);
    check(doubled.exchanged(50, 0x10, 0x90), "a double speed game links with a normal speed one");
}

// Nobody there, or nobody ready
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#disconnects
void LinkCableTest::testNoPartner()
{
    // Never arms the port
    LinkTestWire idle;
    idle.start(LinkTestPrograms::sender(0x10, 5, 0x81, link_test::PAUSE), LinkTestPrograms::idle());
    idle.run(200);
    check(idle.getPlayer(0).ram(4) == 0xFF && !idle.getPlayer(0).isStuck(), "a game that isn't ready answers $FF");
    check(idle.getPlayer(1).ram(0) == 0, "and gets no interrupt");
    check(!idle.getPlayer(0).getCable().inUse(), "and the cable doesn't count as in use");

    LinkTestWire both(3);
    both.start(LinkTestPrograms::sender(0x10, 5, 0x81, link_test::PAUSE),
               LinkTestPrograms::sender(0x20, 5, 0x81, link_test::PAUSE));
    both.run(1000);
    check(both.getPlayer(0).ram(4) == 0xFF && both.getPlayer(1).ram(4) == 0xFF,
          "two games clocking the cable don't wait forever");

    // The second player has no game open
    LinkTestWire alone;
    alone.getPlayer(0).start(LinkTestPrograms::sender(0x10, 5, 0x81, link_test::PAUSE), HardwareModel::GameBoy);
    alone.run(100);
    check(alone.getPlayer(0).ram(4) == 0xFF, "a player without a game answers $FF");

    const std::vector<uint8_t> program = LinkTestPrograms::sender(0x10, 5, 0x81, link_test::PAUSE);
    Emulator emulator(LinkTestPrograms::cartridge(program, false), {}, LinkTestPrograms::bootROM(false),
                      HardwareModel::GameBoy);
    for (int frame = 0; frame < 100; ++frame) emulator.runFrame([](const FrameBuffer &) {});
    check(emulator.getSaveData().at(4) == 0xFF, "without a cable a transfer receives $FF");

    LinkTestWire super;
    super.getPlayer(0).start(LinkTestPrograms::sender(0x10, 5, 0x81, link_test::PAUSE), HardwareModel::SuperGameBoy);
    super.getPlayer(1).start(LinkTestPrograms::receiver(0x90), HardwareModel::GameBoy);
    super.run(100);
    check(super.getPlayer(0).ram(4) == 0xFF && !super.getPlayer(1).getCable().hasPartner(),
          "the Super Game Boy isn't linked");
}

// The other side leaves or restarts during a transfer
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#disconnects
void LinkCableTest::testInterruptions()
{
    LinkTestWire lost(50);
    lost.start(LinkTestPrograms::sender(0x10, 5, 0x81, link_test::PAUSE), LinkTestPrograms::receiver(0x90));
    check(lost.runUntilWaiting(), "a transfer waits for its reply");
    lost.getPlayer(0).getCable().disconnected();
    lost.getPlayer(1).getCable().disconnected();
    lost.run(200);
    check(lost.getPlayer(0).ram(4) == 0xFF && !lost.getPlayer(0).isStuck(), "disconnecting ends the wait with $FF");

    LinkTestWire closed(50);
    closed.start(LinkTestPrograms::sender(0x10, 5, 0x81, link_test::PAUSE), LinkTestPrograms::receiver(0x90));
    closed.runUntilWaiting();
    closed.getPlayer(1).stop();
    closed.run(500);
    check(closed.getPlayer(0).ram(4) == 0xFF && !closed.getPlayer(0).isStuck(), "closing the other game ends the wait");

    LinkTestWire reset(10);
    reset.start(LinkTestPrograms::sender(0x10, 40, 0x81, link_test::PAUSE), LinkTestPrograms::receiver(0x90));
    reset.runUntilWaiting();
    reset.start(LinkTestPrograms::sender(0x40, 30, 0x81, link_test::PAUSE), LinkTestPrograms::receiver(0xA0));
    reset.run(1000);
    check(reset.exchanged(30, 0x40, 0xA0) && reset.isValid(), "both games can reset mid-transfer and link again");

    LinkTestWire late(2);
    late.run(20);
    late.getPlayer(1).start(LinkTestPrograms::receiver(0x90), HardwareModel::GameBoy);
    late.run(20);
    late.getPlayer(0).start(LinkTestPrograms::sender(0x10, 20, 0x81, link_test::PAUSE), HardwareModel::GameBoy);
    late.run(1000);
    check(late.exchanged(20, 0x10, 0x90), "ROMs can be opened after connecting");
}

// The games keep step while they exchange data, and only then
void LinkCableTest::testClockLimit()
{
    // About a byte a frame, for the whole test
    LinkTestWire wire(1);
    wire.setSlowness(4);
    wire.start(LinkTestPrograms::sender(0x10, 255, 0x81, 17), LinkTestPrograms::receiver(0x90));
    wire.run(900);
    check(wire.getLargestLead() <= 6, "the games stay together while the cable is in use");
    check(wire.getPlayer(0).getFrames() > 150, "and keep running");

    LinkTestWire idle(1);
    idle.setSlowness(4);
    idle.start(LinkTestPrograms::idle(), LinkTestPrograms::idle());
    idle.run(900);
    check(idle.getPlayer(0).getFrames() == 900, "a slow player doesn't slow down a game that doesn't link");
}

// Passes the messages between two cables, without emulators
void LinkCableTest::pass(LinkCable &a, LinkCable &b)
{
    for (const LinkMessage &message : a.takeOutgoing()) b.receive(message);
    for (const LinkMessage &message : b.takeOutgoing()) a.receive(message);
}

// When transfers are answered
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#delays-and-synchronization
void LinkCableTest::testClocks()
{
    LinkCable a, b;
    for (LinkCable *cable : {&a, &b})
    {
        cable->connected();
        cable->gameStarted();
    }
    pass(a, b);
    a.setClock(1000000);
    b.setClock(5000000);
    a.beginTransfer(1, 4096);
    pass(a, b);
    IncomingTransfer first;
    const bool arrived = b.tryToGetIncoming(first);
    check(arrived, "the first transfer is answered at once");
    if (!arrived) return;
    b.answer(first, 2, true);
    pass(a, b);
    uint8_t reply = 0;
    check(a.tryToGetReply(reply) && reply == 2 && a.inUse() && b.inUse(), "an answer puts the cable in use");

    a.setClock(1000000 + linkcable::MAX_AHEAD + 1);
    check(a.tooFarAhead() && !b.tooFarAhead(), "only the side that is ahead is held back");
    b.setClock(5010000);
    b.sendClock();
    pass(a, b);
    check(!a.tooFarAhead(), "until the other catches up");

    // a is 50000 clocks further than b
    a.setClock(1060000);
    a.beginTransfer(3, 4096);
    pass(a, b);
    check(!b.tryToGetIncoming(first), "a transfer isn't answered before its time");
    b.beginTransfer(4, 4096);
    check(b.tryToGetIncoming(first), "unless the other side waits too");
}

// Messages survive being sent, and anything else is refused
void LinkCableTest::testProtocol()
{
    LinkMessage message = LinkMessage::transfer(0x01020304, 0xFFFFFFFF, 0x1122334455667788, 4096, 0xA5);
    const std::vector<uint8_t> bytes = message.encode();
    LinkDecoder decoder;
    decoder.add(bytes.data(), bytes.size());
    LinkMessage decoded;
    check(decoder.tryToGetMessage(decoded) && decoded.getSession() == message.getSession()
          && decoded.getSequence() == message.getSequence()
          && decoded.getTime() == message.getTime() && decoded.getDuration() == message.getDuration()
          && decoded.getByte() == message.getByte(), "a message survives encoding");

    const std::vector<uint8_t> bad[] = {{0xFF, 0xFF, 3}, {0, 1, 99}, {0, 0, 1}, {0, 6, 1, 'H', 'T', 'T', 'P', 1}};
    for (const std::vector<uint8_t> &input : bad)
    {
        LinkDecoder strict;
        strict.add(input.data(), input.size());
        check(!strict.tryToGetMessage(message) && strict.failed(), "bytes that aren't a message are refused");
    }

    // Random bytes and random fields must neither crash nor be trusted
    std::srand(1);
    for (int round = 0; round < 20000; ++round)
    {
        LinkDecoder fuzzed;
        for (int i = 0; i < 40; ++i)
        {
            const uint8_t byte = static_cast<uint8_t>(std::rand() >> 4);
            fuzzed.add(&byte, 1);
            fuzzed.tryToGetMessage(message);
        }
    }
    LinkCable cable;
    cable.connected();
    cable.gameStarted();
    for (int round = 0; round < 200000; ++round)
    {
        const uint32_t sequence = static_cast<uint32_t>(std::rand() % 4);
        const uint64_t time = static_cast<uint64_t>(std::rand()) * 0x123456789ABCDEFull;
        const uint32_t duration = static_cast<uint32_t>(std::rand() % 5000);
        const bool flag = std::rand() % 2 == 0;
        LinkMessage random;
        switch (std::rand() % 4)
        {
            case 0: random = LinkMessage::state(true, 1); break;
            case 1: random = LinkMessage::transfer(1, sequence, time, duration, 0); break;
            case 2: random = LinkMessage::reply(sequence, time, 0, flag, flag); break;
            default: random = LinkMessage::clock(time); break;
        }
        cable.receive(random);
        cable.setClock(static_cast<uint64_t>(round) * 100);
        cable.tooFarAhead();
        if (round % 3 == 0) cable.beginTransfer(1, 4096);
        IncomingTransfer incoming;
        if (cable.tryToGetIncoming(incoming)) cable.answer(incoming, 1, true);
    }
    check(true, "random messages don't crash");

    check(!cable.receive(LinkMessage::transfer(1, 1, 0, 1, 0)), "an impossible transfer is refused");
}

bool LinkCableTest::run()
{
    testExchange();
    testColor();
    testNoPartner();
    testInterruptions();
    testClockLimit();
    testClocks();
    testProtocol();
    std::printf("%s\n", failures ? "Some tests failed" : "All tests passed");
    return failures == 0;
}
