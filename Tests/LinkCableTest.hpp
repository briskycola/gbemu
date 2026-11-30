#pragma once

#include "Core/IO/LinkCable.hpp"

// Tests the link cable without a network: two emulators run small programs
// and their messages travel through queues, which can be slow.
//
// The programs follow Pan Docs' procedure: the master loads SB, writes SC = $81
// (or $83 for the fast clock) and waits for bit 7 to clear, with a delay before
// each byte. The slave loads SB, writes SC = $80 and has the serial interrupt
// at $0058 store each byte and get ready for the next.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff02--sc-serial-transfer-control
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#delays-and-synchronization
// https://gbdev.io/pandocs/Interrupt_Sources.html#int-58--serial-interrupt
//
// Comments next to the machine code name its instructions. $A000 is the
// cartridge RAM each program stores its received bytes in.
class LinkCableTest
{
    private:
        int failures = 0;

        // Prints whether a test passed
        void check(bool condition, const char *what);

        // Passes the messages between two cables, without emulators
        static void pass(LinkCable &a, LinkCable &b);

        void testExchange();
        void testColor();
        void testNoPartner();
        void testInterruptions();
        void testClockLimit();
        void testClocks();
        void testProtocol();

    public:
        // Runs every test. Returns whether all of them passed.
        bool run();
};
