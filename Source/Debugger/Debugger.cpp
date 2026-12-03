#include "Debugger/Debugger.hpp"
#include "Core/Emulator.hpp"
#include <stdexcept>

Debugger::~Debugger()
{
    attach(nullptr);
}

void Debugger::attach(Emulator *newEmulator)
{
    if (emulator) emulator->attachDebugger(nullptr);
    emulator = newEmulator;
    if (emulator) emulator->attachDebugger(this);
    mode = Mode::Run;
    reason = PauseReason::None;
}

void Debugger::addBreakpoint(uint16_t address)
{
    breakpoints.insert(address);
}

void Debugger::removeBreakpoint(uint16_t address)
{
    breakpoints.erase(address);
}

void Debugger::toggleBreakpoint(uint16_t address)
{
    if (!breakpoints.erase(address)) breakpoints.insert(address);
}

bool Debugger::hasBreakpoint(uint16_t address) const
{
    return breakpoints.count(address) != 0;
}

void Debugger::clearBreakpoints()
{
    breakpoints.clear();
}

void Debugger::run()
{
    mode = Mode::Run;
}

void Debugger::pause()
{
    mode = Mode::Step;
    stepReason = PauseReason::Requested;
}

void Debugger::stepInto()
{
    mode = Mode::Step;
    stepReason = PauseReason::Step;
}

// A CALL or RST returns to the instruction after it, with SP back where it
// was. Waiting for SP too means a recursive call to the same subroutine,
// which comes back to that address deeper in the stack, doesn't stop it early.
void Debugger::stepOver()
{
    if (!emulator) throw std::logic_error("Stepping needs an emulator");
    const CPUState state = emulator->getCPUState();
    const uint8_t opcode = emulator->peek(state.pc);
    if (!Disassembler::isCall(opcode))
    {
        stepInto();
        return;
    }
    mode = Mode::StepOver;
    stepTarget = static_cast<uint16_t>(state.pc + Disassembler::length(opcode));
    stepSP = state.sp;
}

// The subroutine's return pops its return address, taking SP above where it
// is now. Returns from deeper calls, and from interrupts, leave SP at or
// below it.
void Debugger::stepOut()
{
    if (!emulator) throw std::logic_error("Stepping needs an emulator");
    const CPUState state = emulator->getCPUState();
    mode = Mode::StepOut;
    stepSP = state.sp;
    // The instruction paused before runs without the debugger being asked
    // about it, so look at it now
    previousWasReturn = Disassembler::isReturn(emulator->peek(state.pc));
}

void Debugger::runTo(uint16_t address)
{
    mode = Mode::RunTo;
    stepTarget = address;
}

Instruction Debugger::disassemble(uint16_t address) const
{
    if (!emulator) throw std::logic_error("Disassembling needs an emulator");
    std::array<uint8_t, debugger::MAX_INSTRUCTION_LENGTH> bytes{};
    for (uint8_t byteIndex = 0; byteIndex < debugger::MAX_INSTRUCTION_LENGTH; byteIndex++)
        bytes[byteIndex] = emulator->peek(static_cast<uint16_t>(address + byteIndex));
    return Disassembler::disassemble(address, bytes);
}

bool Debugger::pauseFor(PauseReason reason)
{
    reason = reason;
    mode = Mode::Run;
    return true;
}

bool Debugger::beforeInstruction(uint16_t pc)
{
    switch (mode)
    {
        case Mode::Run:
            break;
        case Mode::Step:
            return pauseFor(stepReason);
        case Mode::StepOver:
            if (pc == stepTarget && emulator->getCPUState().sp >= stepSP) return pauseFor(PauseReason::Step);
            break;
        case Mode::StepOut:
        {
            const bool returnedFromCall = previousWasReturn && emulator->getCPUState().sp > stepSP;
            previousWasReturn = Disassembler::isReturn(emulator->peek(pc));
            if (returnedFromCall) return pauseFor(PauseReason::Step);
            break;
        }
        case Mode::RunTo:
            if (pc == stepTarget) return pauseFor(PauseReason::Step);
            break;
    }
    if (hasBreakpoint(pc)) return pauseFor(PauseReason::Breakpoint);
    return false;
}
