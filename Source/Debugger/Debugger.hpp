// Breakpoints and stepping, on top of the core's DebugHooks
//
// The debugger decides where the CPU pauses; whoever runs the emulator still
// calls Emulator::runFrame(). To step, call stepInto() (or another command)
// while paused, then call runFrame() until it returns RunResult::Paused. That
// can take more than one call, since a frame may end first.
//
// What each command runs to, besides any breakpoint on the way:
//   run()       nothing else: until a breakpoint
//   pause()     the next instruction
//   stepInto()  the next instruction, which may be in a subroutine
//   stepOver()  like stepInto(), but a CALL or RST runs until its
//               subroutine returns
//   stepOut()   the instruction after the current subroutine returns
//   runTo()     an address
//
// After it pauses, the debugger goes back to run(), so a runFrame() without a
// new command goes on until a breakpoint.

#pragma once

#include "Core/Debug/DebugHooks.hpp"
#include "Debugger/Disassembler.hpp"
#include <cstdint>
#include <set>

class Emulator;

// Why the debugger last paused
enum class PauseReason
{
    None,       // It hasn't paused
    Breakpoint, // It reached a breakpoint
    Step,       // A step, or runTo(), finished
    Requested,  // pause() asked it to
};

class Debugger : public DebugHooks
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
        std::set<uint16_t> breakpoints;
        Mode mode = Mode::Run;
        PauseReason reason = PauseReason::None;
        PauseReason stepReason = PauseReason::Step; // What finishing Mode::Step means
        uint16_t stepTarget = 0;
        uint16_t stepSP = 0;
        bool previousWasReturn = false; // For StepOut: the last instruction run was a return

        // Pauses with this reason, and goes back to Mode::Run
        bool pauseFor(PauseReason reason);

    public:
        Debugger() = default;
        ~Debugger() override;
        Debugger(const Debugger &) = delete;
        Debugger &operator=(const Debugger &) = delete;

        // Attaches to an emulator, or detaches (nullptr). Attaching to a new
        // emulator detaches from the old one, so do it before the old one is
        // destroyed. Breakpoints are kept.
        void attach(Emulator *newEmulator);

        // Breakpoints on an instruction's address
        void addBreakpoint(uint16_t address);
        void removeBreakpoint(uint16_t address);
        void toggleBreakpoint(uint16_t address);
        bool hasBreakpoint(uint16_t address) const;
        void clearBreakpoints();
        const std::set<uint16_t> &getBreakpoints() const { return breakpoints; }

        // Commands for the next runFrame()s. The step commands look at the
        // instruction the CPU is paused before, so they need an emulator.
        void run();
        void pause();
        void stepInto();
        void stepOver();
        void stepOut();
        void runTo(uint16_t address);

        PauseReason pauseReason() const { return reason; }

        // The instruction at an address, as the CPU sees memory now. Needs an
        // emulator.
        Instruction disassemble(uint16_t address) const;

        bool beforeInstruction(uint16_t pc) override;
};
