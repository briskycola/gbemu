#include "LinkTestPrograms.hpp"
#include <algorithm>

std::vector<uint8_t> LinkTestPrograms::bootROM(bool color)
{
    std::vector<uint8_t> rom(color ? link_test::CGB_BOOT_ROM_SIZE : link_test::DMG_BOOT_ROM_SIZE, 0x00);
    // JP $00FC; the CGB's boot ROM has a hole at $0100-$01FF
    rom[0] = 0xC3; rom[1] = 0xFC; rom[2] = 0x00;
    rom[0xFC] = 0x3E; rom[0xFD] = color ? 0x11 : 0x01; // LD A, n
    rom[0xFE] = 0xE0; rom[0xFF] = 0x50;                // LDH ($50), A
    return rom;
}

std::vector<uint8_t> LinkTestPrograms::cartridge(const std::vector<uint8_t> &program, bool color)
{
    std::vector<uint8_t> rom(link_test::ROM_SIZE, 0x00);
    rom[0x100] = 0xC3; rom[0x101] = 0x50; rom[0x102] = 0x01; // JP $0150
    rom[0x143] = color ? 0xC0 : 0x00;
    rom[0x147] = 0x03; // MBC1+RAM+BATTERY
    rom[0x149] = 0x02; // 8 KiB
    // Turn RAM on and point HL to it
    std::vector<uint8_t> code = {0x31, 0xFE, 0xFF, 0x3E, 0x0A, 0xEA, 0x00, 0x00, 0x21, 0x00, 0xA0};
    code.insert(code.end(), program.begin(), program.end());
    std::copy(code.begin(), code.end(), rom.begin() + 0x150);
    const std::vector<uint8_t> interrupt = receiverInterrupt();
    std::copy(interrupt.begin(), interrupt.end(), rom.begin() + 0x58);
    uint8_t checksum = 0;
    for (size_t address = 0x134; address <= 0x14C; ++address)
        checksum = static_cast<uint8_t>(checksum - rom[address] - 1);
    rom[0x14D] = checksum;
    return rom;
}

std::vector<uint8_t> LinkTestPrograms::sender(uint8_t first, uint8_t count, uint8_t control, uint8_t pause)
{
    return
    {
        0x06, first, 0x0E, count,
        0x16, pause,              // loop: LD D, pause
        0x1E, 0x00,               // LD E, 0
        0x1D, 0x20, 0xFD,         // DEC E; JR NZ
        0x15, 0x20, 0xF8,         // DEC D; JR NZ
        0x78, 0xE0, 0x01, 0x04,   // LD A, B; LDH (SB), A; INC B
        0x3E, control, 0xE0, 0x02,// LDH (SC), A
        0xF0, 0x02, 0xCB, 0x7F, 0x20, 0xFA, // wait for SC bit 7 to clear
        0xF0, 0x01, 0x22,         // LDH A, (SB); LD (HL+), A
        0x0D, 0x20, 0xE2,         // DEC C; JR NZ, loop
        0x18, 0xFE,
    };
}

std::vector<uint8_t> LinkTestPrograms::receiver(uint8_t first)
{
    return
    {
        0x06, first, 0x78, 0xE0, 0x01, 0x3E, 0x08, 0xE0, 0xFF, 0x3E, 0x80, 0xE0, 0x02,
        0xFB, 0x18, 0xFE,
    };
}

// https://gbdev.io/pandocs/Interrupt_Sources.html#int-58--serial-interrupt
std::vector<uint8_t> LinkTestPrograms::receiverInterrupt()
{
    return {0xF0, 0x01, 0x22, 0x04, 0x78, 0xE0, 0x01, 0x3E, 0x80, 0xE0, 0x02, 0xD9};
}

std::vector<uint8_t> LinkTestPrograms::idle()
{
    return {0x18, 0xFE}; // JR to itself
}
