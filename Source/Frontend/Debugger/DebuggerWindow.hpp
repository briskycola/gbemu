#pragma once

#include "Debugger/Debugger.hpp"
#include <QString>
#include <QWidget>
#include <functional>
#include <utility>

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
// calls showPause() and stops running frames; the commands here call the
// onResume callback to let it run again. After each frame it calls
// frameDone(), which is how stepping a frame knows where the frame ends. The debugger is only attached to the
// emulator while this window is open or there are breakpoints, so otherwise
// the game runs as fast as without it.
class DebuggerWindow final : public QWidget
{
    private:
        Debugger debugger;
        Emulator *emulator = nullptr;
        bool attached = false;
        bool open = false;
        bool paused = false;
        // Step Frame is running: pause once this frame is done
        bool frameStepPending = false;
        std::function<void()> onResume;
        // The ROM whose symbol file was looked for
        QString symbolsROMPath;

        DisassemblyView *disassembly;
        RegistersView *registers;
        MemoryView *memory;
        StackView *stack;
        BreakpointsView *breakpointsView;
        QLabel *status;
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

        QAction *addCommand(const QString &text, const QKeySequence &shortcut, const std::function<void()> &command);
        // Lets the game run after a command
        void resume(const QString &message);
        // Attaches the debugger while it is needed, and detaches it otherwise
        void updateAttachment();
        void updateActions();
        void refreshPanes();
        // A breakpoint or watchpoint was added, changed or removed
        void breakpointsChanged();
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

        void setOnResume(std::function<void()> callback) { onResume = std::move(callback); }
};
