#pragma once

#include <QString>
#include <cstdint>

class Debugger;
class Emulator;

// What the assistant's tools can do to the running game. The debugger window
// implements it, with the same commands as its toolbar, so a tool does
// exactly what the user could have done by hand.
//
// The commands that let the game go on (run, the steps, runTo) return at once.
// The game runs in the main window's frames, and the window tells the
// assistant when a frame is done and when the debugger pauses.
class GameControl
{
    public:
        virtual ~GameControl() = default;

        // The game, or nullptr when none is open
        virtual Emulator *currentEmulator() = 0;
        virtual Debugger &currentDebugger() = 0;

        // Whether the CPU is paused in the debugger, and why
        virtual bool isPausedInDebugger() const = 0;
        virtual QString pauseDescription() const = 0;

        // The debugger's commands
        virtual void breakIn() = 0;
        virtual void run() = 0;
        virtual void stepInto() = 0;
        virtual void stepOver() = 0;
        virtual void stepOut() = 0;
        virtual void stepFrame() = 0;
        virtual void runTo(uint16_t address) = 0;

        // Emulation > Reset. Returns whether the game restarted.
        virtual bool resetGame() = 0;

        // A breakpoint or watchpoint was added or removed
        virtual void breakpointsChanged() = 0;
        // Memory or registers were written, so the panes are out of date
        virtual void stateChanged() = 0;
};
