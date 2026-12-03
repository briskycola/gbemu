#pragma once

#include <QString>
#include <cstdint>

// Hex numbers as the debugger shows them: uppercase, without a $
namespace hex
{
    inline QString byte(uint8_t value)
    {
        return QStringLiteral("%1").arg(value, 2, 16, QLatin1Char('0')).toUpper();
    }

    inline QString word(uint16_t value)
    {
        return QStringLiteral("%1").arg(value, 4, 16, QLatin1Char('0')).toUpper();
    }

    // Reads a 16-bit hex number, with or without a $. Returns whether it was one.
    inline bool parseWord(QString text, uint16_t &value)
    {
        text = text.trimmed();
        if (text.startsWith(QLatin1Char('$'))) text.remove(0, 1);
        bool ok = false;
        const uint parsed = text.toUInt(&ok, 16);
        if (!ok || parsed > 0xFFFF) return false;
        value = static_cast<uint16_t>(parsed);
        return true;
    }
}
