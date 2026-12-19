// Breakpoints, watchpoints and stepping, on top of the core's DebugHooks
//
// The debugger decides where the CPU pauses; whoever runs the emulator still
// calls Emulator::runFrame(). To step, call stepInto() (or another command)
// while paused, then call runFrame() until it returns RunResult::Paused. That
// can take more than one call, since a frame may end first.
//
// What each command runs to, besides any breakpoint or watchpoint on the way:
//   run()       nothing else: until a breakpoint or watchpoint
//   pause()     the next instruction
//   stepInto()  the next instruction, which may be in a subroutine
//   stepOver()  like stepInto(), but a CALL or RST runs until its
//               subroutine returns
//   stepOut()   the instruction after the current subroutine returns
//   runTo()     an address
//
// After it pauses, the debugger goes back to run(), so a runFrame() without a
// new command goes on until a breakpoint or watchpoint.
//
// Breakpoints know which bank they are in. A game with more than 32 KiB of ROM
// switches banks in and out at $4000-$7FFF, so different code runs at the
// same address; a breakpoint set on code in bank 3 pauses only when bank 3
// is there. The boot ROM counts as a bank of its own, since the cartridge's
// code takes its place at $0000-$00FF once it is done.

#pragma once

#include "Core/Debug/DebugHooks.hpp"
#include "Debugger/BreakCondition.hpp"
#include "Debugger/Disassembler.hpp"
#include "Debugger/Symbols.hpp"
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class Emulator;

namespace debugger
{
    // The bank of a breakpoint that pauses whichever bank is at its address
    static constexpr int32_t ANY_BANK = -1;
    // The bank the boot ROM is in, while it covers part of the cartridge
    static constexpr int32_t BOOT_ROM_BANK = -2;

    static constexpr size_t ADDRESS_COUNT = 0x10000;
}

// Pauses before the instruction at an address, in a bank, when its condition holds
struct Breakpoint
{
    uint16_t address = 0;
    int32_t bank = debugger::ANY_BANK;
    BreakCondition condition;
    bool enabled = true;
};

enum class WatchKind
{
    Read,
    Write,
    ReadOrWrite,
};

// Pauses after an instruction reads or writes an address from start to end,
// when its condition holds. Interrupts pushing PC count as writes.
struct Watchpoint
{
    uint16_t start = 0;
    uint16_t end = 0;
    WatchKind kind = WatchKind::Write;
    BreakCondition condition;
    bool enabled = true;
};

// The access that set off a watchpoint, and the instruction that made it
struct WatchHit
{
    uint16_t address = 0;
    uint8_t value = 0;
    bool write = false;
    uint16_t pc = 0;
};

// Why the debugger last paused
enum class PauseReason
{
    None,       // It hasn't paused
    Breakpoint, // It reached a breakpoint
    Watchpoint, // An instruction read or wrote a watched address (see lastWatchHit())
    Step,       // A step, or runTo(), finished
    Requested,  // pause() asked it to
};

class Debugger : public DebugHooks, public AddressLabels
{
    private:
        enum class Mode
        {
            Run,
            Step,     // Pause before the next instruction
            StepOver, // Pause at stepTarget once SP is back to stepSP
            StepOut,  // Pause after a return takes SP above stepSP
            RunTo,    // Pause at stepTarget
        };

        Emulator *emulator = nullptr;
        std::vector<Breakpoint> breakpoints;
        std::vector<Watchpoint> watchpoints;
        // Which addresses have a breakpoint or are watched, so each
        // instruction and access is checked at once
        std::bitset<debugger::ADDRESS_COUNT> breakpointAddresses;
        std::bitset<debugger::ADDRESS_COUNT> watchedAddresses;
        Symbols symbols;

        Mode mode = Mode::Run;
        PauseReason reason = PauseReason::None;
        PauseReason stepReason = PauseReason::Step; // What finishing Mode::Step means
        uint16_t stepTarget = 0;
        uint16_t stepSP = 0;
        bool previousWasReturn = false; // For StepOut: the last instruction run was a return
        // The instruction running now, which watchpoints blame
        uint16_t runningPC = 0;
        bool watchHitPending = false;
        WatchHit watchHit;

        // Pauses with this reason, and goes back to Mode::Run
        bool pauseFor(PauseReason newReason);
        // Before a command lets the CPU go on: the instruction paused before
        // runs without the debugger being asked about it
        void prepareToGo();
        void rebuildAddresses();
        bool bankMatches(const Breakpoint &breakpoint, uint16_t address) const;
        void checkWatchpoints(uint16_t address, uint8_t value, bool write);

    public:
        Debugger() = default;
        ~Debugger() override;
        Debugger(const Debugger &) = delete;
        Debugger &operator=(const Debugger &) = delete;

        // Attaches to an emulator, or detaches (nullptr). Attaching to a new
        // emulator detaches from the old one, so do it before the old one is
        // destroyed. Breakpoints, watchpoints and symbols are kept.
        void attach(Emulator *newEmulator);

        // The bank at an address now (debugger::BOOT_ROM_BANK in the boot
        // ROM), or debugger::ANY_BANK without an emulator
        int32_t bankAt(uint16_t address) const;

        // Breakpoints. The ones that take an address mean the breakpoint at
        // that address in the bank there now.
        void addBreakpoint(uint16_t address);
        void addBreakpoint(const Breakpoint &breakpoint);
        void removeBreakpoint(uint16_t address);
        void toggleBreakpoint(uint16_t address);
        bool hasBreakpoint(uint16_t address) const;
        const Breakpoint *breakpointAt(uint16_t address) const;
        void setBreakpoint(size_t index, const Breakpoint &breakpoint);
        void removeBreakpointAt(size_t index);
        void clearBreakpoints();
        const std::vector<Breakpoint> &getBreakpoints() const { return breakpoints; }

        void addWatchpoint(const Watchpoint &watchpoint);
        void setWatchpoint(size_t index, const Watchpoint &watchpoint);
        void removeWatchpointAt(size_t index);
        void clearWatchpoints();
        const std::vector<Watchpoint> &getWatchpoints() const { return watchpoints; }

        // Whether any breakpoint or watchpoint is set
        bool hasAnyBreakpoint() const { return !breakpoints.empty() || !watchpoints.empty(); }

        // Labels from a symbol file
        Symbols &getSymbols() { return symbols; }
        const Symbols &getSymbols() const { return symbols; }
        // The label at an address in the bank there now, or ""
        std::string labelAt(uint16_t address) const override;

        // Commands for the next runFrame()s. The step commands look at the
        // instruction the CPU is paused before, so they need an emulator.
        void run();
        void pause();
        void stepInto();
        void stepOver();
        void stepOut();
        void runTo(uint16_t address);

        PauseReason pauseReason() const { return reason; }
        const WatchHit &lastWatchHit() const { return watchHit; }

        // The instruction at an address, as the CPU sees memory now, with
        // labels. Needs an emulator.
        Instruction disassemble(uint16_t address) const;

        bool beforeInstruction(uint16_t pc) override;
        void onRead(uint16_t address, uint8_t value) override;
        void onWrite(uint16_t address, uint8_t value) override;
};
