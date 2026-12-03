#pragma once

#include "Debugger/Debugger.hpp"
#include "Frontend/Debugger/Hex.hpp"
#include <QString>
#include <cstdint>

// Places in memory as the debugger shows them, like BGB: the region and its
// bank, then the address. ROM3:4000 is $4000 in ROM bank 3, WRA1:D000 is
// $D000 in work RAM bank 1, and BOOT:0000 is the boot ROM.
// https://gbdev.io/pandocs/Memory_Map.html
namespace places
{
    // Whether more than one bank can be at an address
    inline bool isBanked(uint16_t address)
    {
        return address < 0xA000 || (address >= 0xD000 && address < 0xE000) || (address >= 0xF000 && address < 0xFE00);
    }

    // An address in a bank. debugger::ANY_BANK leaves the bank out.
    inline QString name(uint16_t address, int32_t bank)
    {
        const QString number = bank >= 0 ? QString::number(bank, 16).toUpper() : QString();
        QString region;
        if (bank == debugger::BOOT_ROM_BANK) region = QStringLiteral("BOOT");
        else if (address < 0x8000) region = QStringLiteral("ROM") + number;
        else if (address < 0xA000) region = QStringLiteral("VRA") + number;
        else if (address < 0xC000) region = QStringLiteral("SRA");
        else if (address < 0xD000) region = QStringLiteral("WRA0");
        else if (address < 0xE000) region = QStringLiteral("WRA") + number;
        else if (address < 0xFE00) region = QStringLiteral("ECH");
        else if (address < 0xFEA0) region = QStringLiteral("OAM");
        else if (address < 0xFF00) region = QStringLiteral("----");
        else if (address < 0xFF80) region = QStringLiteral("I/O");
        else if (address < 0xFFFF) region = QStringLiteral("HRA");
        else region = QStringLiteral("IE");
        return region + QLatin1Char(':') + hex::word(address);
    }

    // An address in the bank there now
    inline QString current(const Debugger &debugger, uint16_t address)
    {
        return name(address, debugger.bankAt(address));
    }

    // Reads what someone typed for an address: a label from the symbol file,
    // or hex, with or without a $. Labels come first, since one like "Add"
    // is hex too. Returns false if it is neither.
    inline bool parse(const Debugger &debugger, const QString &text, uint16_t &address)
    {
        uint32_t bank = 0;
        if (debugger.getSymbols().find(text.trimmed().toStdString(), bank, address)) return true;
        return hex::parseWord(text, address);
    }
}
