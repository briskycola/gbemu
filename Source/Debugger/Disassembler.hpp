// Turns machine code into text, in the syntax of RGBDS, the assembler most
// Game Boy homebrew is written with: lowercase mnemonics, [ ] around
// addresses, and hex numbers with a $.
// https://rgbds.gbdev.io/docs/gbz80.7
// https://gbdev.io/pandocs/CPU_Instruction_Set.html

#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace debugger
{
    // The longest instruction is an opcode and a 16-bit operand
    static constexpr uint8_t MAX_INSTRUCTION_LENGTH = 3;

    static constexpr uint8_t OPCODE_CB_PREFIX = 0xCB;
    static constexpr uint8_t OPCODE_STOP      = 0x10;
}

// One instruction, as it is in memory and as text
struct Instruction
{
    uint16_t address = 0;
    uint8_t length = 1; // 1 to 3 bytes
    std::array<uint8_t, debugger::MAX_INSTRUCTION_LENGTH> bytes{}; // Only the first length bytes are the instruction's
    std::string text;   // Such as "ld a, [$C000]". An opcode the CPU doesn't have is "db $D3".
};

// Gives the label of an address, for the disassembly to show instead of it
class AddressLabels
{
    public:
        virtual ~AddressLabels() = default;
        // The label of an address, or "" if it has none
        virtual std::string labelAt(uint16_t address) const = 0;
};

class Disassembler
{
    private:
        // Each opcode's text. Operands are filled in from the bytes after it:
        //   {b}  an 8-bit value              $42
        //   {w}  a 16-bit value              $C000
        //   {a}  a 16-bit address            $C000, or its label
        //   {r}  where a relative jump goes  $0150, or its label
        //   {h}  an LDH address              [$FF44], or [its label]
        //   {s}  a signed 8-bit value        $05 or -$03
        //   {o}  the same, as an offset      +$05 or -$03
        // nullptr marks the 11 opcodes the CPU doesn't have, and $CB is the
        // prefix of the second table.
        // https://gbdev.io/pandocs/CPU_Instruction_Set.html
        // https://gbdev.io/gb-opcodes/optables/
        static const std::array<const char *, 256> OPCODES;

        // The $CB table is regular: an operation in the top bits, a register
        // in the low 3
        static const std::array<const char *, 8> CB_REGISTERS;
        static const std::array<const char *, 8> CB_SHIFTS;
        static const std::array<const char *, 4> CB_BIT_OPERATIONS;

        static std::string hexByte(uint8_t value);
        static std::string hexWord(uint16_t value);
        static std::string signedByte(int8_t value);
        // The text of a $CB-prefixed instruction
        static std::string cbText(uint8_t opcode);

    public:
        // How many bytes the instruction starting with this opcode takes.
        // STOP takes 2, since a padding byte follows it.
        static uint8_t length(uint8_t opcode);

        // The instruction at address, given the bytes there. Bytes past its
        // length are ignored. Relative jumps show where they go. With labels,
        // addresses the instruction jumps to, calls or reads and
        // writes show as their labels: "call Main", "ld a, [wLives]". Other
        // 16-bit numbers stay numbers, since "ld hl, $C000" may not be an
        // address at all.
        static Instruction disassemble(uint16_t address, const std::array<uint8_t, debugger::MAX_INSTRUCTION_LENGTH> &bytes,
                                       const AddressLabels *labels = nullptr);

        // Whether an opcode calls a subroutine (CALL, conditional or not, and
        // RST), which returns to the instruction after it
        static bool isCall(uint8_t opcode);

        // Whether an opcode returns from a subroutine (RET, conditional or
        // not, and RETI)
        static bool isReturn(uint8_t opcode);

    private:
        // An address as its label, if it has one
        static std::string addressText(uint16_t address, const AddressLabels *labels);
};
