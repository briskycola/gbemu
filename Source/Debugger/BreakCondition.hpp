// A condition for a breakpoint or watchpoint, such as "a == $05" or
// "[hl] != 0 && zf"
//
// Values are numbers ($C0A0, 0xC0A0 or 49312), registers (a, f, b, c, d, e,
// h, l, af, bc, de, hl, sp, pc), flags (zf, nf, hf, cf, which are 0 or 1),
// ime, and for watchpoints the byte read or written (value) and its address
// (address). [x] is the byte at address x. Values compare with == (or =),
// !=, <, <=, > and >=, combine with && and ||, and ! negates. A value on its
// own is true when it isn't 0. Names are case-insensitive.

#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

class Emulator;

// What a watchpoint saw, for the value and address names
struct WatchedAccess
{
    uint16_t address = 0;
    uint8_t value = 0;
};

class BreakCondition
{
    private:
        enum class Operation : uint8_t
        {
            Number, Register, Read, Not,
            Equal, NotEqual, Less, LessEqual, Greater, GreaterEqual,
            And, Or,
        };

        // One step of the condition, in postfix order: numbers and registers
        // push a value, the rest pop their operands and push the result
        class Step
        {
            public:
                Operation operation;
                uint32_t value; // The number, or which register
        };

        // The names a condition can use, and what Step::value is for each
        enum Name : uint32_t
        {
            A, F, B, C, D, E, H, L, AF, BC, DE, HL, SP, PC,
            ZF, NF, HF, CF, IME, VALUE, ADDRESS,
            NAME_COUNT,
        };
        static const std::array<const char *, NAME_COUNT> NAMES;

        std::vector<Step> steps;
        std::string source;

        friend class BreakConditionParser;

    public:
        // Reads a condition. Empty text is a condition that always holds.
        // Returns false, and says why in error, if the text isn't one. Without
        // allowAccess, value and address aren't allowed (they mean nothing to
        // a breakpoint).
        static bool parse(const std::string &text, bool allowAccess, BreakCondition &condition, std::string &error);

        bool isEmpty() const { return steps.empty(); }
        // The text it was read from
        const std::string &text() const { return source; }

        bool evaluate(const Emulator &emulator, const WatchedAccess &access = WatchedAccess()) const;
};
