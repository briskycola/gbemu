#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace link_test
{
    static constexpr size_t DMG_BOOT_ROM_SIZE = 256;
    static constexpr size_t CGB_BOOT_ROM_SIZE = 2304;
    static constexpr size_t ROM_SIZE          = 0x8000;

    // How long a program waits before each byte, which gives the receiver
    // time to get ready
    static constexpr uint8_t PAUSE = 4;
}

// The small programs the link cable tests run, as machine code
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff02--sc-serial-transfer-control
class LinkTestPrograms
{
    public:
        // Turns off the boot ROM as its last instruction, so $0100 comes next
        static std::vector<uint8_t> bootROM(bool color);

        // A cartridge with 8 KiB of battery-backed RAM, where the programs
        // leave what they received. getSaveData() reads it.
        static std::vector<uint8_t> cartridge(const std::vector<uint8_t> &program, bool color);

        // Sends count bytes counting up from first on the internal clock, with
        // a pause before each, and stores what came back
        static std::vector<uint8_t> sender(uint8_t first, uint8_t count, uint8_t control, uint8_t pause);

        // Answers with bytes counting up from first, on the external clock
        static std::vector<uint8_t> receiver(uint8_t first);

        // The receiver's serial interrupt handler. It stores each byte and
        // gets ready for the next one.
        static std::vector<uint8_t> receiverInterrupt();

        // Does nothing, forever
        static std::vector<uint8_t> idle();
};
