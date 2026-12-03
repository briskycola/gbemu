#include "Frontend/Debugger/DebuggerWindow.hpp"
#include "Core/Emulator.hpp"
#include "Frontend/Debugger/DisassemblyView.hpp"
#include "Frontend/Debugger/Hex.hpp"
#include "Frontend/Debugger/MemoryView.hpp"
#include "Frontend/Debugger/RegistersView.hpp"
#include "Frontend/Debugger/StackView.hpp"
#include <QAction>
#include <QCloseEvent>
#include <QLabel>
#include <QShowEvent>
#include <QSplitter>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>

DebuggerWindow::DebuggerWindow(QWidget *parent) : QWidget(parent, Qt::Window)
{
    setWindowTitle(tr("Debugger"));
    resize(debugger_window::DEFAULT_WIDTH, debugger_window::DEFAULT_HEIGHT);

    disassembly = new DisassemblyView(debugger);
    disassembly->setOnBreakpointsChanged([this] { updateAttachment(); });
    registers = new RegistersView;
    registers->setOnEdited([this]
        {
            disassembly->showPC(emulator->getCPUState().pc);
            stack->refresh();
        });
    memory = new MemoryView;
    memory->setOnEdited([this]
        {
            // A write can change code, registers like LY, or the stack
            disassembly->viewport()->update();
            registers->refresh();
            stack->refresh();
        });
    stack = new StackView;
    stack->setOnActivated([this](uint16_t address) { disassembly->goTo(address); });

    QToolBar *toolBar = new QToolBar;
    toolBar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    runAction = addCommand(tr("Run"), QKeySequence(Qt::Key_F9), [this]
        {
            frameStepPending = false;
            debugger.run();
            resume(tr("Running"));
        });
    breakAction = addCommand(tr("Break"), QKeySequence(Qt::Key_Escape), [this]
        {
            debugger.pause();
            resume(tr("Breaking…"));
        });
    stepIntoAction = addCommand(tr("Step Into"), QKeySequence(Qt::Key_F7), [this]
        {
            debugger.stepInto();
            resume(tr("Stepping…"));
        });
    stepOverAction = addCommand(tr("Step Over"), QKeySequence(Qt::Key_F8), [this]
        {
            debugger.stepOver();
            resume(tr("Stepping over…"));
        });
    stepOutAction = addCommand(tr("Step Out"), QKeySequence(Qt::SHIFT | Qt::Key_F8), [this]
        {
            debugger.stepOut();
            resume(tr("Stepping out…"));
        });
    // Runs to the end of the frame, so its sound plays, and pauses at the
    // start of the next one. Holding the key steps frame after frame.
    stepFrameAction = addCommand(tr("Step Frame"), QKeySequence(Qt::Key_F6), [this]
        {
            frameStepPending = true;
            debugger.run();
            resume(tr("Running to the end of the frame…"));
        });
    runToCursorAction = addCommand(tr("Run to Cursor"), QKeySequence(Qt::Key_F4), [this]
        {
            frameStepPending = false;
            const uint16_t target = disassembly->cursorAddress();
            debugger.runTo(target);
            resume(tr("Running to %1…").arg(hex::word(target)));
        });
    toggleBreakpointAction = addCommand(tr("Toggle Breakpoint"), QKeySequence(Qt::Key_F2), [this]
        {
            disassembly->toggleBreakpointAtCursor();
        });
    goToAction = addCommand(tr("Go To…"), QKeySequence(Qt::CTRL | Qt::Key_G), [this]
        {
            if (memory->hasFocus()) memory->askGoTo();
            else disassembly->askGoTo();
        });
    for (QAction *action : {runAction, breakAction, stepIntoAction, stepOverAction, stepOutAction,
                            stepFrameAction, runToCursorAction})
        toolBar->addAction(action);
    toolBar->addSeparator();
    toolBar->addAction(toggleBreakpointAction);
    toolBar->addAction(goToAction);

    QSplitter *top = new QSplitter(Qt::Horizontal);
    top->addWidget(disassembly);
    top->addWidget(registers);
    top->setStretchFactor(0, 3);
    top->setStretchFactor(1, 1);
    QSplitter *bottom = new QSplitter(Qt::Horizontal);
    bottom->addWidget(memory);
    bottom->addWidget(stack);
    bottom->setStretchFactor(0, 3);
    bottom->setStretchFactor(1, 1);
    QSplitter *panes = new QSplitter(Qt::Vertical);
    panes->addWidget(top);
    panes->addWidget(bottom);
    panes->setStretchFactor(0, 3);
    panes->setStretchFactor(1, 2);

    status = new QLabel;
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->addWidget(toolBar);
    layout->addWidget(panes, 1);
    layout->addWidget(status);

    refreshTimer = new QTimer(this);
    refreshTimer->setInterval(debugger_window::RUNNING_REFRESH_MILLISECONDS);
    connect(refreshTimer, &QTimer::timeout, this, &DebuggerWindow::refreshPanes);

    setEmulator(nullptr);
}

DebuggerWindow::~DebuggerWindow()
{
    debugger.attach(nullptr);
}

QAction *DebuggerWindow::addCommand(const QString &text, const QKeySequence &shortcut,
                                    const std::function<void()> &command)
{
    QAction *action = new QAction(text, this);
    action->setShortcut(shortcut);
    action->setToolTip(QStringLiteral("%1 (%2)").arg(text, shortcut.toString(QKeySequence::NativeText)));
    connect(action, &QAction::triggered, this, command);
    addAction(action);
    return action;
}

void DebuggerWindow::setEmulator(Emulator *newEmulator)
{
    if (attached) debugger.attach(nullptr);
    attached = false;
    emulator = newEmulator;
    paused = false;
    frameStepPending = false;
    disassembly->setEmulator(emulator);
    registers->setEmulator(emulator);
    memory->setEmulator(emulator);
    stack->setEmulator(emulator);
    updateAttachment();
    if (emulator) disassembly->showPC(emulator->getCPUState().pc);
    status->setText(emulator ? tr("Running") : tr("No game"));
    updateActions();
}

void DebuggerWindow::updateAttachment()
{
    const bool needed = emulator && (open || paused || !debugger.getBreakpoints().empty());
    if (needed == attached) return;
    debugger.attach(needed ? emulator : nullptr);
    attached = needed;
}

void DebuggerWindow::updateActions()
{
    const bool canStep = emulator && paused;
    runAction->setEnabled(canStep);
    stepIntoAction->setEnabled(canStep);
    stepOverAction->setEnabled(canStep);
    stepOutAction->setEnabled(canStep);
    stepFrameAction->setEnabled(canStep);
    breakAction->setEnabled(emulator && !paused);
    runToCursorAction->setEnabled(emulator != nullptr);
    toggleBreakpointAction->setEnabled(emulator != nullptr);
    goToAction->setEnabled(emulator != nullptr);
    registers->setEditable(canStep);
    if (open && emulator && !paused) refreshTimer->start();
    else refreshTimer->stop();
}

void DebuggerWindow::refreshPanes()
{
    registers->refresh();
    memory->refresh();
    stack->refresh();
    disassembly->viewport()->update();
}

void DebuggerWindow::resume(const QString &message)
{
    paused = false;
    disassembly->hidePC();
    status->setText(message);
    updateActions();
    if (onResume) onResume();
}

void DebuggerWindow::frameDone()
{
    if (!frameStepPending) return;
    frameStepPending = false;
    // Pause before the next frame's first instruction
    debugger.stepInto();
}

void DebuggerWindow::showPause()
{
    // Whatever paused it, a frame being stepped is over
    frameStepPending = false;
    paused = true;
    updateAttachment();
    if (!isVisible()) show();
    raise();
    activateWindow();
    disassembly->showPC(emulator->getCPUState().pc);
    disassembly->setFocus();
    refreshPanes();
    status->setText(pauseMessage());
    updateActions();
}

QString DebuggerWindow::pauseMessage() const
{
    const QString pc = hex::word(emulator->getCPUState().pc);
    switch (debugger.pauseReason())
    {
        case PauseReason::Breakpoint: return tr("Paused at a breakpoint at %1").arg(pc);
        case PauseReason::Step:
        case PauseReason::Requested: return tr("Paused at %1").arg(pc);
        case PauseReason::None: break;
    }
    return tr("Paused");
}

void DebuggerWindow::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (event->spontaneous()) return; // Restored from minimized
    open = true;
    updateAttachment();
    if (emulator && !paused) disassembly->showPC(emulator->getCPUState().pc);
    refreshPanes();
    updateActions();
}

// Closing the window lets a paused game go on, since nothing else could
void DebuggerWindow::closeEvent(QCloseEvent *event)
{
    open = false;
    frameStepPending = false;
    if (paused)
    {
        debugger.run();
        resume(tr("Running"));
    }
    updateAttachment();
    updateActions();
    QWidget::closeEvent(event);
}
