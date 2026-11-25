#include "Core/Common/Common.hpp"
#include "Core/CPU/CPU.hpp"
#include "Core/Emulator.hpp"
#include "Core/Common/Register.hpp"
#include "Core/Memory/IORegisters.hpp"
#include "Core/Memory/MMU.hpp"

// The CPU instructions. Results and flags follow Pan Docs:
// https://gbdev.io/pandocs/CPU_Instruction_Set.html
// https://gbdev.io/pandocs/CPU_Registers_and_Flags.html
//
// Every memory access goes through busRead/busWrite, which take one machine
// cycle each, so the order of the accesses here is their real order on the bus.

// ADC
void CPU::opcodeAdcImpl(uint8_t value)
{
    uint8_t accumulator = registerA.getValue();
    uint8_t carry = registerF.getCarryFlagValue();

    uint32_t fullResult = accumulator + value + carry;
    uint8_t result = static_cast<uint8_t>(fullResult);

    setFlagZero(result == 0);
    setFlagSubtract(false);
    // Half carry: the low nibbles overflow past bit 3.
    // Carry: the sum overflows past bit 7.
    setFlagHalfCarry(((accumulator & 0xF) + (value & 0xF) + carry) > 0xF);
    setFlagCarry(fullResult > 0xFF);

    registerA.set(result);
}

void CPU::opcodeAdc()
{
    opcodeAdcImpl(getByteFromPC());
}

void CPU::opcodeAdc(const ByteRegister &operandRegister)
{
    opcodeAdcImpl(operandRegister.getValue());
}

void CPU::opcodeAdc(const Address &&address)
{
    opcodeAdcImpl(busRead(address));
}

// ADD
void CPU::opcodeAddImpl(uint8_t accumulator, uint8_t value)
{
    uint32_t result = accumulator + value;
    registerA.set(static_cast<uint8_t>(result));

    setFlagZero(registerA.getValue() == 0);
    setFlagSubtract(false);
    // Half carry out of bit 3, carry out of bit 7
    setFlagHalfCarry((accumulator & 0xF) + (value & 0xF) > 0xF);
    setFlagCarry((result & 0x100) != 0);
}

void CPU::opcodeAddA()
{
    opcodeAddImpl(registerA.getValue(), getByteFromPC());
}

void CPU::opcodeAddA(const ByteRegister &operandRegister)
{
    opcodeAddImpl(registerA.getValue(), operandRegister.getValue());
}

void CPU::opcodeAddA(const Address &address)
{
    opcodeAddImpl(registerA.getValue(), busRead(address));
}

void CPU::opcodeAddHLImpl(uint16_t value)
{
    uint16_t oldHL = registerHL.getValue();
    uint32_t result = oldHL + value;

    setFlagSubtract(false);
    // 16-bit add: half carry out of bit 11, carry out of bit 15
    setFlagHalfCarry((oldHL & 0xFFF) + (value & 0xFFF) > 0xFFF);
    setFlagCarry((result & 0x10000) != 0);

    registerHL.set(static_cast<uint16_t>(result));
}

void CPU::opcodeAddHL(const RegisterPair &operandRegister)
{
    opcodeAddHLImpl(operandRegister.getValue());
}

void CPU::opcodeAddHL(const WordRegister &operandRegister)
{
    opcodeAddHLImpl(operandRegister.getValue());
}

void CPU::opcodeAddSP()
{
    uint16_t oldSP = sp.getValue();
    int8_t value = getSignedByteFromPC();

    int32_t result = static_cast<int32_t>(oldSP + value);

    setFlagZero(false);
    setFlagSubtract(false);
    // SP + signed offset sets the flags from the low byte:
    // half carry out of bit 3 and carry out of bit 7
    setFlagHalfCarry(((oldSP ^ value ^ (result & 0xFFFF)) & 0x10) == 0x10);
    setFlagCarry(((oldSP ^ value ^ (result & 0xFFFF)) & 0x100) == 0x100);

    sp.set(static_cast<uint16_t>(result));
}

// AND
void CPU::opcodeAndImpl(uint8_t value)
{
    uint8_t accumulator = registerA.getValue();
    uint8_t result = accumulator & value;

    registerA.set(result);

    setFlagZero(registerA.getValue() == 0);
    setFlagSubtract(false);
    setFlagHalfCarry(true);
    setFlagCarry(false);
}

void CPU::opcodeAnd()
{
    opcodeAndImpl(getByteFromPC());
}

void CPU::opcodeAnd(ByteRegister &operandRegister)
{
    opcodeAndImpl(operandRegister.getValue());
}

void CPU::opcodeAnd(Address &&address)
{
    opcodeAndImpl(busRead(address));
}

// BIT
void CPU::opcodeBitImpl(const uint8_t bit, const uint8_t value)
{
    setFlagZero(!checkBit(value, bit));
    setFlagSubtract(false);
    setFlagHalfCarry(true);
}

void CPU::opcodeBit(const uint8_t bit, ByteRegister &operandRegister)
{
    opcodeBitImpl(bit, operandRegister.getValue());
}

void CPU::opcodeBit(const uint8_t bit, Address &&address)
{
    opcodeBitImpl(bit, busRead(address));
}

// CALL
void CPU::opcodeCall()
{
    uint16_t address = getWordFromPC();
    stackPush(pc);
    pc.set(address);
}

void CPU::opcodeCall(Condition condition)
{
    if (isConditon(condition))
    {
        opcodeCall();
    }

    else
    {
        getWordFromPC();
    }
}

// CCF
void CPU::opcodeCcf()
{
    setFlagSubtract(false);
    setFlagHalfCarry(false);
    setFlagCarry(!registerF.carryFlag());
}

// CP
void CPU::opcodeCpImpl(const uint8_t value)
{
    uint8_t accumulator = registerA.getValue();
    uint8_t result = static_cast<uint8_t>(accumulator - value);

    setFlagZero(result == 0);
    setFlagSubtract(true);
    // Half carry: the low nibble needs a borrow from bit 4
    setFlagHalfCarry(((accumulator & 0xF) - (value & 0xF)) < 0);
    setFlagCarry(accumulator < value);
}

void CPU::opcodeCp()
{
    opcodeCpImpl(getByteFromPC());
}

void CPU::opcodeCp(const ByteRegister &operandRegister)
{
    opcodeCpImpl(operandRegister.getValue());
}

void CPU::opcodeCp(const Address &address)
{
    opcodeCpImpl(busRead(address));
}

// CPL
void CPU::opcodeCpl()
{
    uint8_t accumulator = registerA.getValue();
    uint8_t result = ~accumulator;
    registerA.set(result);

    setFlagSubtract(true);
    setFlagHalfCarry(true);
}

// DAA
void CPU::opcodeDaa()
{
    uint8_t accumulator = registerA.getValue();

    // Adjust A back into binary-coded decimal after an add or
    // subtract. 0x06 fixes the low digit and 0x60 the high digit
    // when it went past 9 (or carried/borrowed).
    uint16_t correction = registerF.carryFlag() ? 0x60 : 0x00;

    if (registerF.halfCarryFlag() || !registerF.subtractionFlag() && ((accumulator & 0x0F) > 9))
    {
        correction |= 0x06;
    }

    if (registerF.carryFlag() || (!registerF.subtractionFlag() && (accumulator > 0x99)))
    {
        correction |= 0x60;
    }

    if (registerF.subtractionFlag())
    {
        accumulator = static_cast<uint8_t>(accumulator - correction);
    }

    else
    {
        accumulator = static_cast<uint8_t>(accumulator + correction);
    }

    // A high-digit correction (0x60) means the result carried
    if (((correction << 2) & 0x100) != 0)
    {
        setFlagCarry(true);
    }

    setFlagZero(accumulator == 0);
    setFlagHalfCarry(false);
    registerA.set(static_cast<uint8_t>(accumulator));
}

// DEC
void CPU::opcodeDec(ByteRegister &targetRegister)
{
    targetRegister.decrement();

    setFlagZero(targetRegister.getValue() == 0);
    setFlagSubtract(true);
    // Decrementing borrows from bit 4 when the low nibble wraps to 0xF
    setFlagHalfCarry((targetRegister.getValue() & 0x0F) == 0x0F);
}

void CPU::opcodeDec(RegisterPair &targetRegister)
{
    iduCycle(targetRegister.getValue());
    targetRegister.decrement();
}

void CPU::opcodeDec(WordRegister &targetRegister)
{
    iduCycle(targetRegister.getValue());
    targetRegister.decrement();
}

void CPU::opcodeDec(Address &&address)
{
    uint8_t value = busRead(address);
    uint8_t result = static_cast<uint8_t>(value - 1);
    busWrite(address, result);

    setFlagZero(result == 0);
    setFlagSubtract(true);
    // Decrementing borrows from bit 4 when the low nibble wraps to 0xF
    setFlagHalfCarry((result & 0x0F) == 0x0F);
}

// DI clears IME immediately and cancels a pending EI
// https://gbdev.io/pandocs/Interrupts.html#ime-interrupt-master-enable-flag-write-only
void CPU::opcodeDi()
{
    isInterruptEnabled = false;
    imeEnableDelay = 0;
}

// EI
// IME is set only after the instruction following EI. Another EI in the
// meantime doesn't restart that delay.
// https://gbdev.io/pandocs/Interrupts.html#ime-interrupt-master-enable-flag-write-only
void CPU::opcodeEi()
{
    if (!isInterruptEnabled && imeEnableDelay == 0) imeEnableDelay = cpu::EI_ENABLE_DELAY;
}

// INC
void CPU::opcodeInc(ByteRegister &targetRegister)
{
    targetRegister.increment();

    setFlagZero(targetRegister.getValue() == 0);
    setFlagSubtract(false);
    // Incrementing carries into bit 4 when the low nibble wraps to 0x0
    setFlagHalfCarry((targetRegister.getValue() & 0x0F) == 0x00);
}

void CPU::opcodeInc(RegisterPair &targetRegister)
{
    iduCycle(targetRegister.getValue());
    targetRegister.increment();
}

void CPU::opcodeInc(WordRegister &targetRegister)
{
    iduCycle(targetRegister.getValue());
    targetRegister.increment();
}

void CPU::opcodeInc(Address &&address)
{
    uint8_t value = busRead(address);
    uint8_t result = static_cast<uint8_t>(value + 1);
    busWrite(address, result);

    setFlagZero(result == 0);
    setFlagSubtract(false);
    // Incrementing carries into bit 4 when the low nibble wraps to 0x0
    setFlagHalfCarry((result & 0x0F) == 0x00);
}

// JP
void CPU::opcodeJp()
{
    uint16_t address = getWordFromPC();
    pc.set(address);
}

void CPU::opcodeJp(Condition condition)
{
    if (isConditon(condition))
    {
        opcodeJp();
    }

    else
    {
        getWordFromPC();
    }
}

void CPU::opcodeJp(const Address &address)
{
    pc.set(registerHL.getValue());
}

// JR
void CPU::opcodeJr()
{
    int8_t offset = getSignedByteFromPC();

    uint16_t oldPC = pc.getValue();
    uint16_t newPC = static_cast<uint16_t>(oldPC + offset);
    pc.set(newPC);
}

void CPU::opcodeJr(Condition condition)
{
    if (isConditon(condition))
    {
        opcodeJr();
    }

    else
    {
        getSignedByteFromPC();
    }
}

// HALT
// See https://gbdev.io/pandocs/halt.html
void CPU::opcodeHalt()
{
    const uint8_t pendingInterrupts =
        emulator.mmu.read(Address(io::INTERRUPT_FLAG_REGISTER)) &
        emulator.mmu.read(Address(mmu::INTERRUPT_ENABLE_REGISTER)) & cpu::INTERRUPT_MASK;

    // IME set, or nothing pending: halt normally. The CPU wakes once
    // [IE] & [IF] != 0 and, if IME is set, the interrupt is handled first.
    // An EI right before this HALT still takes effect afterwards as usual.
    if (isInterruptEnabled || pendingInterrupts == 0)
    {
        isHalted = true;
        return;
    }

    // HALT bug: IME = 0 and an interrupt is pending. HALT ends immediately
    // and PC fails to be incremented.
    if (imeEnableDelay > 0)
    {
        // EI immediately before HALT: the interrupt is serviced, but it
        // returns to the HALT, which runs again and waits for another
        // interrupt. Pointing PC back at the HALT makes the dispatch on the
        // next tick push the HALT's own address. This wins over a following RST.
        isInterruptEnabled = true;
        imeEnableDelay = 0;
        pc.decrement();
    }
    else
    {
        // The byte after HALT is read twice. If it is an RST, its pushed
        // return address points at the RST itself.
        haltBug = true;
    }
}

// LD
void CPU::opcodeLd(ByteRegister &targetRegister)
{
    uint8_t byte = getByteFromPC();
    targetRegister.set(byte);
}

void CPU::opcodeLd(ByteRegister &targetRegister, const ByteRegister &sourceRegister)
{
    targetRegister.set(sourceRegister.getValue());
}

void CPU::opcodeLd(ByteRegister &targetRegister, const Address &address)
{
    targetRegister.set(busRead(address));
}

void CPU::opcodeLd(RegisterPair& targetRegister)
{
    uint16_t word = getWordFromPC();
    targetRegister.set(word);
}

void CPU::opcodeLd(WordRegister& targetRegister)
{
    uint16_t word = getWordFromPC();
    targetRegister.set(word);
}

void CPU::opcodeLd(WordRegister &targetRegister, const RegisterPair &sourceRegister)
{
    targetRegister.set(sourceRegister.getValue());
}

void CPU::opcodeLd(const Address &address)
{
    uint8_t byte = getByteFromPC();
    busWrite(address, byte);
}

void CPU::opcodeLd(const Address &address, const ByteRegister &sourceRegister)
{
    busWrite(address, sourceRegister.getValue());
}

void CPU::opcodeLd(const Address &address, const WordRegister &sourceRegister)
{
    busWrite(address, sourceRegister.getLowByte());
    busWrite(address + 1, sourceRegister.getHighByte());
}

// (nn), A
void CPU::opcodeLdToAddr(const ByteRegister &sourceRegister)
{
    uint16_t address = getWordFromPC();
    busWrite(Address(address), sourceRegister.getValue());
}

void CPU::opcodeLdFromAddr(ByteRegister &targetRegister)
{
    uint16_t word = getWordFromPC();
    targetRegister.set(busRead(word));
}

// LDD
//uint8_t CPU::opcodeLddImpl(uint8_t value)
//{
//    reg.set(emu)
//}

void CPU::opcodeLdd(ByteRegister &targetRegister, const Address &address)
{
    targetRegister.set(busRead(address, OAMCorruption::ReadIncrease));
    registerHL.decrement();
}

void CPU::opcodeLdd(const Address &address, const ByteRegister &sourceRegister)
{
    busWrite(address, sourceRegister.getValue());
    registerHL.decrement();
}

// LDH

// A, (n)
void CPU::opcodeLdhIntoA()
{
    uint8_t offset = getByteFromPC();
    Address address = Address(mmu::IO_ADDRESS_START + offset);

    uint8_t value = busRead(address);
    registerA.set(value);
}

// (n), A
void CPU::opcodeLdhIntoData()
{
    uint8_t offset = getByteFromPC();
    Address address = Address(mmu::IO_ADDRESS_START + offset);

    busWrite(address, registerA.getValue());
}

// (reg), A
void CPU::opcodeLdhIntoC()
{
    uint8_t offset = registerC.getValue();
    Address address = Address(mmu::IO_ADDRESS_START + offset);

    busWrite(address, registerA.getValue());
}

// A, (reg)
void CPU::opcodeLdhCIntoA()
{
    Address address = Address(mmu::IO_ADDRESS_START + registerC.getValue());
    registerA.set(busRead(address));
}

// LDHL
void CPU::opcodeLdhl()
{
    uint16_t oldSP = sp.getValue();
    int8_t value = getSignedByteFromPC();
    int32_t result = static_cast<int32_t>(oldSP + value);

    setFlagZero(false);
    setFlagSubtract(false);
    // SP + signed offset sets the flags from the low byte:
    // half carry out of bit 3 and carry out of bit 7
    setFlagHalfCarry(((oldSP ^ value ^ (result & 0xFFFF)) & 0x10) == 0x10);
    setFlagCarry(((oldSP ^ value ^ (result & 0xFFFF)) & 0x100) == 0x100);

    registerHL.set(static_cast<uint16_t>(result));
}

// LDI
void CPU::opcodeLdi(ByteRegister &targetRegister, const Address &address)
{
    targetRegister.set(busRead(address, OAMCorruption::ReadIncrease));
    registerHL.increment();
}

void CPU::opcodeLdi(const Address &address, const ByteRegister &sourceRegister)
{
    busWrite(address, sourceRegister.getValue());
    registerHL.increment();
}

// NOP
void CPU::opcodeNop()
{
    // Do nothing
    return;
}

// OR
void CPU::opcodeOrImpl(uint8_t value)
{
    uint8_t accumulator = registerA.getValue();
    uint8_t result = accumulator | value;

    registerA.set(result);

    setFlagZero(registerA.getValue() == 0);
    setFlagSubtract(false);
    setFlagHalfCarry(false);
    setFlagCarry(false);
}

void CPU::opcodeOr()
{
    opcodeOrImpl(getByteFromPC());
}

void CPU::opcodeOr(const ByteRegister &operandRegister)
{
    opcodeOrImpl(operandRegister.getValue());
}

void CPU::opcodeOr(const Address &address)
{
    opcodeOrImpl(busRead(address));
}

// POP
void CPU::opcodePop(RegisterPair &targetRegister)
{
    stackPop(targetRegister);
}

// PUSH
void CPU::opcodePush(const RegisterPair &sourceRegister)
{
    stackPush(sourceRegister);
}

// RES
void CPU::opcodeRes(uint8_t bit, ByteRegister &targetRegister)
{
    uint8_t result = clearBit(targetRegister.getValue(), bit);
    targetRegister.set(result);
}

void CPU::opcodeRes(uint8_t bit, Address &&address)
{
    uint8_t value = busRead(address);
    uint8_t result = clearBit(value, bit);
    busWrite(address, result);
}

// RET
void CPU::opcodeRet()
{
    stackPop(pc);
}

// RET cc spends a cycle checking the condition before it pops the address
// https://gbdev.io/pandocs/CPU_Instruction_Set.html
void CPU::opcodeRet(Condition condition)
{
    internalCycle();
    if (isConditon(condition))
    {
        opcodeRet();
    }
}

// RETI returns and sets IME immediately, without EI's delay
// https://gbdev.io/pandocs/Interrupts.html#ime-interrupt-master-enable-flag-write-only
void CPU::opcodeReti()
{
    opcodeRet();
    isInterruptEnabled = true;
    imeEnableDelay = 0;
}

// RL
uint8_t CPU::opcodeRlImpl(uint8_t value)
{
    uint8_t carry = registerF.getCarryFlagValue();
    bool willCarry = checkBit(value, 7);
    uint8_t result = static_cast<uint8_t>(value << 1);

    setFlagCarry(willCarry);
    result |= carry;

    setFlagZero(result == 0);
    setFlagSubtract(false);
    setFlagHalfCarry(false);

    return result;
}

void CPU::opcodeRl(ByteRegister &targetRegister)
{
    uint8_t result = opcodeRlImpl(targetRegister.getValue());
    targetRegister.set(result);
}

void CPU::opcodeRl(Address &&address)
{
    uint8_t result = opcodeRlImpl(busRead(address));
    busWrite(address, result);
}

// RLA
void CPU::opcodeRla()
{
    opcodeRl(registerA);
    setFlagZero(false);
}

// RLC
uint8_t CPU::opcodeRlcImpl(uint8_t value)
{
    uint8_t carryFlag = checkBit(value, 7);
    uint8_t truncatedBit = checkBit(value, 7);
    uint8_t result = static_cast<uint8_t>((value << 1) | truncatedBit);

    setFlagZero(result == 0);
    setFlagSubtract(false);
    setFlagHalfCarry(false);
    setFlagCarry(carryFlag);

    return result;
}

void CPU::opcodeRlc(ByteRegister &targetRegister)
{
    uint8_t result = opcodeRlcImpl(targetRegister.getValue());
    targetRegister.set(result);
}

void CPU::opcodeRlc(Address &&address)
{
    uint8_t result = opcodeRlcImpl(busRead(address));
    busWrite(address, result);
}

// RLCA
void CPU::opcodeRlca()
{
    opcodeRlc(registerA);
    setFlagZero(false);
}

// RR
uint8_t CPU::opcodeRrImpl(uint8_t value)
{
    uint8_t carry = registerF.getCarryFlagValue();
    bool willCarry = checkBit(value, 0);
    uint8_t result = static_cast<uint8_t>(value >> 1);

    result |= (carry << 7);

    setFlagZero(result == 0);
    setFlagSubtract(false);
    setFlagHalfCarry(false);
    setFlagCarry(willCarry);

    return result;
}

void CPU::opcodeRr(ByteRegister &targetRegister)
{
    uint8_t result = opcodeRrImpl(targetRegister.getValue());
    targetRegister.set(result);
}

void CPU::opcodeRr(Address &&address)
{
    uint8_t result = opcodeRrImpl(busRead(address));
    busWrite(address, result);
}

// RRA
void CPU::opcodeRra()
{
    opcodeRr(registerA);
    setFlagZero(false);
}

// RRC
uint8_t CPU::opcodeRrcImpl(uint8_t value)
{
    uint8_t carryFlag = checkBit(value, 0);
    uint8_t truncatedBit = checkBit(value, 0);
    uint8_t result = static_cast<uint8_t>((value >> 1) | (truncatedBit << 7));

    setFlagZero(result == 0);
    setFlagSubtract(false);
    setFlagHalfCarry(false);
    setFlagCarry(carryFlag);

    return result;
}

void CPU::opcodeRrc(ByteRegister &targetRegister)
{
    uint8_t result = opcodeRrcImpl(targetRegister.getValue());
    targetRegister.set(result);
}

void CPU::opcodeRrc(Address &&address)
{
    uint8_t result = opcodeRrcImpl(busRead(address));
    busWrite(address, result);
}

// RRCA
void CPU::opcodeRrca()
{
    opcodeRrc(registerA);
    setFlagZero(false);
}

// RST
void CPU::opcodeRst(uint8_t offset)
{
    stackPush(pc);
    pc.set(offset);
}

// SBC
void CPU::opcodeSbcImpl(const uint8_t value)
{
    uint8_t carry = registerF.getCarryFlagValue();
    uint8_t accumulator = registerA.getValue();

    int32_t fullResult = accumulator - value - carry;
    uint8_t result = static_cast<uint8_t>(fullResult);

    setFlagZero(result == 0);
    setFlagSubtract(true);
    // Half carry: the low nibble needs a borrow from bit 4
    setFlagHalfCarry(((accumulator & 0xF) - (value & 0xF) - carry) < 0);
    setFlagCarry(fullResult < 0);

    registerA.set(result);
}

void CPU::opcodeSbc()
{
    opcodeSbcImpl(getByteFromPC());
}

void CPU::opcodeSbc(ByteRegister &operandRegister)
{
    opcodeSbcImpl(operandRegister.getValue());
}

void CPU::opcodeSbc(Address &&address)
{
    opcodeSbcImpl(busRead(address));
}

// SCF
void CPU::opcodeScf()
{
    setFlagSubtract(false);
    setFlagHalfCarry(false);
    setFlagCarry(true);
}

// SET
void CPU::opcodeSet(uint8_t bit, ByteRegister &targetRegister)
{
    uint8_t result = setBit(targetRegister.getValue(), bit);
    targetRegister.set(result);
}

void CPU::opcodeSet(uint8_t bit, Address &&address)
{
    uint8_t value = busRead(address);
    uint8_t result = setBit(value, bit);
    busWrite(address, result);
}

// SLA
uint8_t CPU::opcodeSlaImpl(uint8_t value)
{
    uint8_t carryBit = checkBit(value, 7);
    uint8_t result = static_cast<uint8_t>(value << 1);

    setFlagZero(result == 0);
    setFlagSubtract(false);
    setFlagHalfCarry(false);
    setFlagCarry(carryBit);

    return result;
}

void CPU::opcodeSla(ByteRegister &targetRegister)
{
    uint8_t result = opcodeSlaImpl(targetRegister.getValue());
    targetRegister.set(result);
}

void CPU::opcodeSla(Address &&address)
{
    uint8_t result = opcodeSlaImpl(busRead(address));
    busWrite(address, result);
}

// SRA
uint8_t CPU::opcodeSraImpl(uint8_t value)
{
    uint8_t carryBit = checkBit(value, 0);
    uint8_t topBit = checkBit(value, 7);
    uint8_t result = static_cast<uint8_t>(value >> 1);

    result = setBitTo(result, 7, topBit);

    setFlagZero(result == 0);
    setFlagSubtract(false);
    setFlagHalfCarry(false);
    setFlagCarry(carryBit);

    return result;
}

void CPU::opcodeSra(ByteRegister &targetRegister)
{
    uint8_t result = opcodeSraImpl(targetRegister.getValue());
    targetRegister.set(result);
}

void CPU::opcodeSra(Address &&address)
{
    uint8_t result = opcodeSraImpl(busRead(address));
    busWrite(address, result);
}

// SRL
uint8_t CPU::opcodeSrlImpl(uint8_t value)
{
    bool leastBitSet = checkBit(value, 0);
    uint8_t result = (value >> 1);

    setFlagZero(result == 0);
    setFlagSubtract(false);
    setFlagHalfCarry(false);
    setFlagCarry(leastBitSet);

    return result;
}

void CPU::opcodeSrl(ByteRegister &targetRegister)
{
    uint8_t result = opcodeSrlImpl(targetRegister.getValue());
    targetRegister.set(result);
}

void CPU::opcodeSrl(Address &&address)
{
    uint8_t result = opcodeSrlImpl(busRead(address));
    busWrite(address, result);
}

// STOP
// https://gbdev.io/pandocs/Reducing_Power_Consumption.html#using-the-stop-instruction
// https://gbdev.io/pandocs/CGB_Registers.html#ff4d--key1spd-cgb-mode-only-prepare-speed-switch
void CPU::opcodeStop()
{
    getByteFromPC(); // STOP is followed by a padding byte.

    // STOP resets DIV
    emulator.timer.resetDivider();

    // On the CGB, STOP after preparing it through KEY1 switches speed
    if (emulator.cgbMode && emulator.speedSwitchPrepared)
    {
        emulator.doubleSpeed = !emulator.doubleSpeed;
        emulator.speedSwitchPrepared = false;
        emulator.speedSwitchPause = cpu::SPEED_SWITCH_PAUSE_CYCLES;
        return;
    }

    // Otherwise the system clock stops until a button is pressed
    isStopped = true;
}

// SUB
void CPU::opcodeSubImpl(uint8_t value)
{
    uint8_t accumulator = registerA.getValue();
    uint8_t result = static_cast<uint8_t>(accumulator - value);

    registerA.set(result);

    setFlagZero(registerA.getValue() == 0);
    setFlagSubtract(true);
    // Half carry: the low nibble needs a borrow from bit 4
    setFlagHalfCarry(((accumulator & 0xF) - (value & 0xF)) < 0);
    setFlagCarry(accumulator < value);
}

void CPU::opcodeSub()
{
    opcodeSubImpl(getByteFromPC());
}

void CPU::opcodeSub(ByteRegister &operandRegister)
{
    opcodeSubImpl(operandRegister.getValue());
}

void CPU::opcodeSub(Address &&address)
{
    opcodeSubImpl(busRead(address));
}

// SWAP
uint8_t CPU::opcodeSwapImpl(uint8_t value)
{
    uint8_t lowerNibble = value & 0x0F;
    uint8_t upperNibble = (value & 0xF0) >> 4;
    uint8_t result = composeNibbles(lowerNibble, upperNibble);

    setFlagZero(result == 0);
    setFlagSubtract(false);
    setFlagHalfCarry(false);
    setFlagCarry(false);

    return result;
}

void CPU::opcodeSwap(ByteRegister &targetRegister)
{
    uint8_t result = opcodeSwapImpl(targetRegister.getValue());
    targetRegister.set(result);
}

void CPU::opcodeSwap(Address &&address)
{
    uint8_t result = opcodeSwapImpl(busRead(address));
    busWrite(address, result);
}

// XOR
void CPU::opcodeXorImpl(uint8_t value)
{
    uint8_t accumulator = registerA.getValue();
    uint8_t result = accumulator ^ value;

    setFlagZero(result == 0);
    setFlagSubtract(false);
    setFlagHalfCarry(false);
    setFlagCarry(false);

    registerA.set(result);
}

void CPU::opcodeXor()
{
    opcodeXorImpl(getByteFromPC());
}

void CPU::opcodeXor(const ByteRegister &operandRegister)
{
    opcodeXorImpl(operandRegister.getValue());
}

void CPU::opcodeXor(const Address &address)
{
    opcodeXorImpl(busRead(address));
}
