#pragma once

#include "Debugger/Debugger.hpp"
#include "Frontend/Assistant/AssistantSession.hpp"
#include "Frontend/Assistant/GameControl.hpp"
#include "Frontend/Debugger/DebuggerViewListener.hpp"
#include <QString>
#include <QWidget>

class AssistantView;
class BreakpointsView;
class DisassemblyView;
class Emulator;
class MemoryView;
class RegistersView;
class StackView;
class QAction;
class QCloseEvent;
class QKeySequence;
class QLabel;
class QShowEvent;
class QTimer;

// The main window, which runs the game, as the debugger window sees it
class DebuggerWindowListener
{
    public:
        virtual ~DebuggerWindowListener() = default;
        // A command lets the game run again
        virtual void debuggerResumed() = 0;
        // Resets the game as Emulation > Reset does, returning whether it did
        virtual bool resetFromDebugger() = 0;
};

namespace debugger_window
{
    static constexpr int DEFAULT_WIDTH  = 900;
    static constexpr int DEFAULT_HEIGHT = 640;
    // While the game runs, the panes are refreshed this often
    static constexpr int RUNNING_REFRESH_MILLISECONDS = 100;
}

// View > Debugger: the CPU debugger, laid out like BGB's. The disassembly is
// top left and the registers top right, the memory bottom left and the stack
// bottom right.
//
// Keys (while this window is active):
//   F9        run                 Esc   break (pause before the next instruction)
//   F7        step into           F8    step over
//   Shift+F8  step out            F4    run to the cursor
//   F6        step frame          F2    toggle a breakpoint
//   Ctrl+G    go to an address or label
//
// The main window runs the game. When the debugger pauses, the main window
// calls showPause() and stops running frames; the commands here tell its
// DebuggerWindowListener to let it run again. After each frame it calls
// frameDone(), which is how stepping a frame knows where the frame ends. The debugger is only attached to the
// emulator while this window is open or there are breakpoints, so otherwise
// the game runs as fast as without it.
//
// The Assistant tab drives the game through the same commands, as a
// GameControl. Closing the window stops it.
class DebuggerWindow final : public QWidget, public GameControl, public DebuggerViewListener
{
    private:
        Debugger debugger;
        Emulator *emulator = nullptr;
        bool attached = false;
        bool windowOpen = false;
        bool paused = false;
        // Step Frame is running: pause once this frame is done
        bool frameStepPending = false;
        DebuggerWindowListener *listener = nullptr;
        // The ROM whose symbol file was looked for
        QString symbolsROMPath;

        DisassemblyView *disassembly;
        RegistersView *registers;
        MemoryView *memory;
        StackView *stack;
        BreakpointsView *breakpointsView;
        QLabel *status;
        // After the debugger, which its tools use
        AssistantSession assistant;
        AssistantView *assistantView;
        QTimer *refreshTimer;

        QAction *runAction;
        QAction *breakAction;
        QAction *stepIntoAction;
        QAction *stepOverAction;
        QAction *stepOutAction;
        QAction *stepFrameAction;
        QAction *runToCursorAction;
        QAction *toggleBreakpointAction;
        QAction *goToAction;
        QAction *loadSymbolsAction;

        QAction *addCommand(const QString &text, const QKeySequence &shortcut, void (DebuggerWindow::*command)());
        // Toolbar commands that aren't GameControl's
        void runToCursor();
        void toggleBreakpointAtCursor();
        // Asks for an address in the memory view if it has the focus,
        // otherwise in the disassembly
        void goToAddress();
        void chooseSymbolFile();
        // Lets the game run after a command
        void resume(const QString &message);
        // Attaches the debugger while it is needed, and detaches it otherwise
        void updateAttachment();
        void updateActions();
        void refreshPanes();
        // Loads game.sym next to game.gb, the first time a ROM is debugged
        void loadSymbolsFor(const QString &romPath);
        void loadSymbols(const QString &path);
        QString pauseMessage() const;

    protected:
        void showEvent(QShowEvent *event) override;
        void closeEvent(QCloseEvent *event) override;

    public:
        explicit DebuggerWindow(QWidget *parent = nullptr);
        ~DebuggerWindow() override;

        // The game to debug, or nullptr when there is none. Call it before
        // the old emulator is destroyed. A symbol file next to the ROM, with
        // the ROM's name and .sym, is loaded.
        void setEmulator(Emulator *newEmulator, const QString &romPath = QString());

        // Emulator::runFrame() returned Paused: shows where
        void showPause();
        // Whether the CPU is paused in the debugger, so the game mustn't run
        bool isPaused() const { return paused; }
        // The main window finished a frame, and played its sound
        void frameDone();

        // Who runs the game, and is told when a command lets it go on
        void setListener(DebuggerWindowListener *newListener) { listener = newListener; }
        void setAssistantSettings(const ChatSettings &settings);
        // The link cable is in use, so the assistant is off
        void setLinked(bool linked);

        // GameControl, and the toolbar's commands
        Emulator *currentEmulator() override { return emulator; }
        Debugger &currentDebugger() override { return debugger; }
        bool isPausedInDebugger() const override { return paused; }
        QString pauseDescription() const override;
        void breakIn() override;
        void run() override;
        void stepInto() override;
        void stepOver() override;
        void stepOut() override;
        void stepFrame() override;
        void runTo(uint16_t address) override;
        bool resetGame() override;
        // A breakpoint or watchpoint was added, changed or removed
        void breakpointsChanged() override;
        void stateChanged() override;

        // DebuggerViewListener: keeps the panes in step with each other
        void registersEdited() override;
        void memoryEdited() override;
        void showCode(uint16_t address) override;
        void showMemory(uint16_t address) override;
        uint16_t suggestedBreakpointAddress() const override;
};
