#include "Debugger/Debugger.hpp"
#include "Core/Emulator.hpp"
#include <algorithm>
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
    watchHitPending = false;
}

int32_t Debugger::bankAt(uint16_t address) const
{
    if (!emulator) return debugger::ANY_BANK;
    if (emulator->bootROMAt(address)) return debugger::BOOT_ROM_BANK;
    return static_cast<int32_t>(emulator->bankAt(address));
}

bool Debugger::bankMatches(const Breakpoint &breakpoint, uint16_t address) const
{
    return breakpoint.bank == debugger::ANY_BANK || breakpoint.bank == bankAt(address);
}

void Debugger::rebuildAddresses()
{
    breakpointAddresses.reset();
    for (const Breakpoint &breakpoint : breakpoints) breakpointAddresses.set(breakpoint.address);
    watchedAddresses.reset();
    for (const Watchpoint &watchpoint : watchpoints)
        for (uint32_t address = watchpoint.start; address <= watchpoint.end; address++) watchedAddresses.set(address);
}

void Debugger::addBreakpoint(uint16_t address)
{
    Breakpoint breakpoint;
    breakpoint.address = address;
    breakpoint.bank = bankAt(address);
    addBreakpoint(breakpoint);
}

void Debugger::addBreakpoint(const Breakpoint &breakpoint)
{
    breakpoints.push_back(breakpoint);
    rebuildAddresses();
}

const Breakpoint *Debugger::breakpointAt(uint16_t address) const
{
    if (!breakpointAddresses.test(address)) return nullptr;
    for (const Breakpoint &breakpoint : breakpoints)
        if (breakpoint.address == address && bankMatches(breakpoint, address)) return &breakpoint;
    return nullptr;
}

bool Debugger::hasBreakpoint(uint16_t address) const
{
    return breakpointAt(address) != nullptr;
}

void Debugger::removeBreakpoint(uint16_t address)
{
    const Breakpoint *breakpoint = breakpointAt(address);
    if (breakpoint) removeBreakpointAt(static_cast<size_t>(breakpoint - breakpoints.data()));
}

void Debugger::toggleBreakpoint(uint16_t address)
{
    if (hasBreakpoint(address)) removeBreakpoint(address);
    else addBreakpoint(address);
}

void Debugger::setBreakpoint(size_t index, const Breakpoint &breakpoint)
{
    breakpoints.at(index) = breakpoint;
    rebuildAddresses();
}

void Debugger::removeBreakpointAt(size_t index)
{
    breakpoints.erase(breakpoints.begin() + static_cast<std::ptrdiff_t>(index));
    rebuildAddresses();
}

void Debugger::clearBreakpoints()
{
    breakpoints.clear();
    rebuildAddresses();
}

void Debugger::addWatchpoint(const Watchpoint &watchpoint)
{
    watchpoints.push_back(watchpoint);
    if (watchpoints.back().end < watchpoints.back().start) std::swap(watchpoints.back().start, watchpoints.back().end);
    rebuildAddresses();
}

void Debugger::setWatchpoint(size_t index, const Watchpoint &watchpoint)
{
    watchpoints.at(index) = watchpoint;
    if (watchpoints[index].end < watchpoints[index].start) std::swap(watchpoints[index].start, watchpoints[index].end);
    rebuildAddresses();
}

void Debugger::removeWatchpointAt(size_t index)
{
    watchpoints.erase(watchpoints.begin() + static_cast<std::ptrdiff_t>(index));
    rebuildAddresses();
}

void Debugger::clearWatchpoints()
{
    watchpoints.clear();
    rebuildAddresses();
}

std::string Debugger::labelAt(uint16_t address) const
{
    const int32_t bank = bankAt(address);
    if (bank < 0) return std::string();
    return symbols.labelAt(static_cast<uint32_t>(bank), address);
}

void Debugger::prepareToGo()
{
    watchHitPending = false;
    if (emulator) runningPC = emulator->getCPUState().pc;
}

void Debugger::run()
{
    prepareToGo();
    mode = Mode::Run;
}

void Debugger::pause()
{
    prepareToGo();
    mode = Mode::Step;
    stepReason = PauseReason::Requested;
}

void Debugger::stepInto()
{
    prepareToGo();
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
    prepareToGo();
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
    prepareToGo();
    mode = Mode::StepOut;
    stepSP = state.sp;
    // The instruction paused before runs without the debugger being asked
    // about it, so look at it now
    previousWasReturn = Disassembler::isReturn(emulator->peek(state.pc));
}

void Debugger::runTo(uint16_t address)
{
    prepareToGo();
    mode = Mode::RunTo;
    stepTarget = address;
}

Instruction Debugger::disassemble(uint16_t address) const
{
    if (!emulator) throw std::logic_error("Disassembling needs an emulator");
    std::array<uint8_t, debugger::MAX_INSTRUCTION_LENGTH> bytes{};
    for (uint8_t byteIndex = 0; byteIndex < debugger::MAX_INSTRUCTION_LENGTH; byteIndex++)
        bytes[byteIndex] = emulator->peek(static_cast<uint16_t>(address + byteIndex));
    if (symbols.empty()) return Disassembler::disassemble(address, bytes);
    return Disassembler::disassemble(address, bytes, this);
}

bool Debugger::pauseFor(PauseReason newReason)
{
    reason = newReason;
    mode = Mode::Run;
    return true;
}

bool Debugger::beforeInstruction(uint16_t pc)
{
    // The instruction before this one read or wrote a watched address
    if (watchHitPending)
    {
        watchHitPending = false;
        return pauseFor(PauseReason::Watchpoint);
    }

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

    if (breakpointAddresses.test(pc))
    {
        for (const Breakpoint &breakpoint : breakpoints)
        {
            if (!breakpoint.enabled || breakpoint.address != pc || !bankMatches(breakpoint, pc)) continue;
            if (breakpoint.condition.evaluate(*emulator)) return pauseFor(PauseReason::Breakpoint);
        }
    }
    runningPC = pc;
    return false;
}

void Debugger::onRead(uint16_t address, uint8_t value)
{
    if (watchedAddresses.test(address)) checkWatchpoints(address, value, false);
}

void Debugger::onWrite(uint16_t address, uint8_t value)
{
    if (watchedAddresses.test(address)) checkWatchpoints(address, value, true);
}

// The CPU can't pause in the middle of an instruction, so a hit is kept for
// the next beforeInstruction(). The first hit of an instruction is the one
// reported.
void Debugger::checkWatchpoints(uint16_t address, uint8_t value, bool write)
{
    if (watchHitPending) return;
    for (const Watchpoint &watchpoint : watchpoints)
    {
        if (!watchpoint.enabled || address < watchpoint.start || address > watchpoint.end) continue;
        if (watchpoint.kind == WatchKind::Read && write) continue;
        if (watchpoint.kind == WatchKind::Write && !write) continue;
        WatchedAccess access;
        access.address = address;
        access.value = value;
        if (!watchpoint.condition.evaluate(*emulator, access)) continue;
        watchHitPending = true;
        watchHit.address = address;
        watchHit.value = value;
        watchHit.write = write;
        watchHit.pc = runningPC;
        return;
    }
}
