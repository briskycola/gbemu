#include "Debugger/Disassembler.hpp"
#include <cstdio>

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
static const char *const OPCODES[256] =
{
    /* 00 */ "nop", "ld bc, {w}", "ld [bc], a", "inc bc", "inc b", "dec b", "ld b, {b}", "rlca",
    /* 08 */ "ld [{a}], sp", "add hl, bc", "ld a, [bc]", "dec bc", "inc c", "dec c", "ld c, {b}", "rrca",
    /* 10 */ "stop", "ld de, {w}", "ld [de], a", "inc de", "inc d", "dec d", "ld d, {b}", "rla",
    /* 18 */ "jr {r}", "add hl, de", "ld a, [de]", "dec de", "inc e", "dec e", "ld e, {b}", "rra",
    /* 20 */ "jr nz, {r}", "ld hl, {w}", "ld [hl+], a", "inc hl", "inc h", "dec h", "ld h, {b}", "daa",
    /* 28 */ "jr z, {r}", "add hl, hl", "ld a, [hl+]", "dec hl", "inc l", "dec l", "ld l, {b}", "cpl",
    /* 30 */ "jr nc, {r}", "ld sp, {w}", "ld [hl-], a", "inc sp", "inc [hl]", "dec [hl]", "ld [hl], {b}", "scf",
    /* 38 */ "jr c, {r}", "add hl, sp", "ld a, [hl-]", "dec sp", "inc a", "dec a", "ld a, {b}", "ccf",
    /* 40 */ "ld b, b", "ld b, c", "ld b, d", "ld b, e", "ld b, h", "ld b, l", "ld b, [hl]", "ld b, a",
    /* 48 */ "ld c, b", "ld c, c", "ld c, d", "ld c, e", "ld c, h", "ld c, l", "ld c, [hl]", "ld c, a",
    /* 50 */ "ld d, b", "ld d, c", "ld d, d", "ld d, e", "ld d, h", "ld d, l", "ld d, [hl]", "ld d, a",
    /* 58 */ "ld e, b", "ld e, c", "ld e, d", "ld e, e", "ld e, h", "ld e, l", "ld e, [hl]", "ld e, a",
    /* 60 */ "ld h, b", "ld h, c", "ld h, d", "ld h, e", "ld h, h", "ld h, l", "ld h, [hl]", "ld h, a",
    /* 68 */ "ld l, b", "ld l, c", "ld l, d", "ld l, e", "ld l, h", "ld l, l", "ld l, [hl]", "ld l, a",
    /* 70 */ "ld [hl], b", "ld [hl], c", "ld [hl], d", "ld [hl], e", "ld [hl], h", "ld [hl], l", "halt", "ld [hl], a",
    /* 78 */ "ld a, b", "ld a, c", "ld a, d", "ld a, e", "ld a, h", "ld a, l", "ld a, [hl]", "ld a, a",
    /* 80 */ "add a, b", "add a, c", "add a, d", "add a, e", "add a, h", "add a, l", "add a, [hl]", "add a, a",
    /* 88 */ "adc a, b", "adc a, c", "adc a, d", "adc a, e", "adc a, h", "adc a, l", "adc a, [hl]", "adc a, a",
    /* 90 */ "sub b", "sub c", "sub d", "sub e", "sub h", "sub l", "sub [hl]", "sub a",
    /* 98 */ "sbc a, b", "sbc a, c", "sbc a, d", "sbc a, e", "sbc a, h", "sbc a, l", "sbc a, [hl]", "sbc a, a",
    /* A0 */ "and b", "and c", "and d", "and e", "and h", "and l", "and [hl]", "and a",
    /* A8 */ "xor b", "xor c", "xor d", "xor e", "xor h", "xor l", "xor [hl]", "xor a",
    /* B0 */ "or b", "or c", "or d", "or e", "or h", "or l", "or [hl]", "or a",
    /* B8 */ "cp b", "cp c", "cp d", "cp e", "cp h", "cp l", "cp [hl]", "cp a",
    /* C0 */ "ret nz", "pop bc", "jp nz, {a}", "jp {a}", "call nz, {a}", "push bc", "add a, {b}", "rst $00",
    /* C8 */ "ret z", "ret", "jp z, {a}", "prefix", "call z, {a}", "call {a}", "adc a, {b}", "rst $08",
    /* D0 */ "ret nc", "pop de", "jp nc, {a}", nullptr, "call nc, {a}", "push de", "sub {b}", "rst $10",
    /* D8 */ "ret c", "reti", "jp c, {a}", nullptr, "call c, {a}", nullptr, "sbc a, {b}", "rst $18",
    /* E0 */ "ldh {h}, a", "pop hl", "ldh [c], a", nullptr, nullptr, "push hl", "and {b}", "rst $20",
    /* E8 */ "add sp, {s}", "jp hl", "ld [{a}], a", nullptr, nullptr, nullptr, "xor {b}", "rst $28",
    /* F0 */ "ldh a, {h}", "pop af", "ldh a, [c]", "di", nullptr, "push af", "or {b}", "rst $30",
    /* F8 */ "ld hl, sp{o}", "ld sp, hl", "ld a, [{a}]", "ei", nullptr, nullptr, "cp {b}", "rst $38",
};

// The $CB table is regular: an operation in the top bits, a register in
// the low 3
static const char *const CB_REGISTERS[8] = {"b", "c", "d", "e", "h", "l", "[hl]", "a"};
static const char *const CB_SHIFTS[8] = {"rlc", "rrc", "rl", "rr", "sla", "sra", "swap", "srl"};
static const char *const CB_BIT_OPERATIONS[4] = {"", "bit", "res", "set"};

static std::string hexByte(uint8_t value)
{
    char text[4];
    std::snprintf(text, sizeof(text), "$%02X", value);
    return text;
}

static std::string hexWord(uint16_t value)
{
    char text[6];
    std::snprintf(text, sizeof(text), "$%04X", value);
    return text;
}

static std::string signedByte(int8_t value)
{
    const uint8_t magnitude = static_cast<uint8_t>(value < 0 ? -value : value);
    return (value < 0 ? "-" : "") + hexByte(magnitude);
}

// An address as its label, if it has one
static std::string addressText(uint16_t address, const AddressLabels *labels)
{
    if (labels)
    {
        const std::string label = labels->labelAt(address);
        if (!label.empty()) return label;
    }
    return hexWord(address);
}

static std::string cbText(uint8_t opcode)
{
    const char *reg = CB_REGISTERS[opcode & 0x07];
    const uint8_t group = opcode >> 6;
    if (group == 0) return std::string(CB_SHIFTS[(opcode >> 3) & 0x07]) + " " + reg;
    const char bit = static_cast<char>('0' + ((opcode >> 3) & 0x07));
    return std::string(CB_BIT_OPERATIONS[group]) + " " + bit + ", " + reg;
}

uint8_t Disassembler::length(uint8_t opcode)
{
    if (opcode == debugger::OPCODE_CB_PREFIX || opcode == debugger::OPCODE_STOP) return 2;
    const char *text = OPCODES[opcode];
    if (text == nullptr) return 1;
    for (const char *formatCharacter = text; *formatCharacter != '\0'; formatCharacter++)
    {
        if (*formatCharacter != '{') continue;
        return formatCharacter[1] == 'w' || formatCharacter[1] == 'a' ? 3 : 2;
    }
    return 1;
}

Instruction Disassembler::disassemble(uint16_t address, const std::array<uint8_t, debugger::MAX_INSTRUCTION_LENGTH> &bytes,
                                      const AddressLabels *labels)
{
    Instruction instruction;
    instruction.address = address;
    const uint8_t opcode = bytes[0];
    instruction.length = length(opcode);
    for (uint8_t byteIndex = 0; byteIndex < instruction.length; byteIndex++) instruction.bytes[byteIndex] = bytes[byteIndex];

    if (opcode == debugger::OPCODE_CB_PREFIX)
    {
        instruction.text = cbText(bytes[1]);
        return instruction;
    }

    const char *format = OPCODES[opcode];
    if (format == nullptr)
    {
        instruction.text = "db " + hexByte(opcode);
        return instruction;
    }

    const uint16_t word = static_cast<uint16_t>(bytes[1] | (bytes[2] << 8));
    const int8_t offset = static_cast<int8_t>(bytes[1]);
    for (const char *formatCharacter = format; *formatCharacter != '\0'; formatCharacter++)
    {
        if (*formatCharacter != '{')
        {
            instruction.text += *formatCharacter;
            continue;
        }
        switch (formatCharacter[1])
        {
            case 'b': instruction.text += hexByte(bytes[1]); break;
            case 'w': instruction.text += hexWord(word); break;
            case 'a': instruction.text += addressText(word, labels); break;
            // A relative jump counts from the instruction after it
            case 'r': instruction.text += addressText(static_cast<uint16_t>(address + instruction.length + offset), labels); break;
            case 'h': instruction.text += "[" + addressText(static_cast<uint16_t>(0xFF00 | bytes[1]), labels) + "]"; break;
            case 's': instruction.text += signedByte(offset); break;
            case 'o': instruction.text += (offset < 0 ? "" : "+") + signedByte(offset); break;
        }
        formatCharacter += 2; // Past the letter and the }
    }
    return instruction;
}

bool Disassembler::isCall(uint8_t opcode)
{
    switch (opcode)
    {
        // CALL
        case 0xC4: case 0xCC: case 0xCD: case 0xD4: case 0xDC:
        // RST
        case 0xC7: case 0xCF: case 0xD7: case 0xDF: case 0xE7: case 0xEF: case 0xF7: case 0xFF:
            return true;
        default:
            return false;
    }
}

bool Disassembler::isReturn(uint8_t opcode)
{
    switch (opcode)
    {
        case 0xC0: case 0xC8: case 0xC9: case 0xD0: case 0xD8: case 0xD9: return true; // RET, RETI
        default: return false;
    }
}
