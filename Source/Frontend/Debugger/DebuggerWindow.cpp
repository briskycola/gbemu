#include "Frontend/Debugger/DebuggerWindow.hpp"
#include "Core/Emulator.hpp"
#include "Frontend/Debugger/AssistantView.hpp"
#include "Frontend/Debugger/BreakpointsView.hpp"
#include "Frontend/Debugger/DisassemblyView.hpp"
#include "Frontend/Debugger/Hex.hpp"
#include "Frontend/Debugger/MemoryView.hpp"
#include "Frontend/Debugger/Places.hpp"
#include "Frontend/Debugger/RegistersView.hpp"
#include "Frontend/Debugger/StackView.hpp"
#include <QAction>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QShowEvent>
#include <QSplitter>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>

DebuggerWindow::DebuggerWindow(QWidget *parent) : QWidget(parent, Qt::Window), assistant(*this)
{
    setWindowTitle(tr("Debugger"));
    resize(debugger_window::DEFAULT_WIDTH, debugger_window::DEFAULT_HEIGHT);

    disassembly = new DisassemblyView(debugger);
    disassembly->setListener(this);
    registers = new RegistersView;
    registers->setListener(this);
    memory = new MemoryView(debugger);
    memory->setListener(this);
    stack = new StackView;
    stack->setListener(this);
    breakpointsView = new BreakpointsView(debugger);
    breakpointsView->setListener(this);

    QToolBar *toolBar = new QToolBar;
    toolBar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    runAction = addCommand(tr("Run"), QKeySequence(Qt::Key_F9), &DebuggerWindow::run);
    breakAction = addCommand(tr("Break"), QKeySequence(Qt::Key_Escape), &DebuggerWindow::breakIn);
    stepIntoAction = addCommand(tr("Step Into"), QKeySequence(Qt::Key_F7), &DebuggerWindow::stepInto);
    stepOverAction = addCommand(tr("Step Over"), QKeySequence(Qt::Key_F8), &DebuggerWindow::stepOver);
    stepOutAction = addCommand(tr("Step Out"), QKeySequence(Qt::SHIFT | Qt::Key_F8), &DebuggerWindow::stepOut);
    stepFrameAction = addCommand(tr("Step Frame"), QKeySequence(Qt::Key_F6), &DebuggerWindow::stepFrame);
    runToCursorAction = addCommand(tr("Run to Cursor"), QKeySequence(Qt::Key_F4), &DebuggerWindow::runToCursor);
    toggleBreakpointAction = addCommand(tr("Toggle Breakpoint"), QKeySequence(Qt::Key_F2),
                                        &DebuggerWindow::toggleBreakpointAtCursor);
    goToAction = addCommand(tr("Go To…"), QKeySequence(Qt::CTRL | Qt::Key_G), &DebuggerWindow::goToAddress);
    for (QAction *action : {runAction, breakAction, stepIntoAction, stepOverAction, stepOutAction,
                            stepFrameAction, runToCursorAction})
        toolBar->addAction(action);
    toolBar->addSeparator();
    loadSymbolsAction = new QAction(tr("Load Symbols…"), this);
    loadSymbolsAction->setToolTip(tr("Load labels from a symbol file (.sym), as RGBDS writes them"));
    connect(loadSymbolsAction, &QAction::triggered, this, &DebuggerWindow::chooseSymbolFile);
    toolBar->addAction(toggleBreakpointAction);
    toolBar->addAction(goToAction);
    toolBar->addAction(loadSymbolsAction);

    QSplitter *top = new QSplitter(Qt::Horizontal);
    top->addWidget(disassembly);
    top->addWidget(registers);
    top->setStretchFactor(0, 3);
    top->setStretchFactor(1, 1);
    QSplitter *bottom = new QSplitter(Qt::Horizontal);
    QTabWidget *tabs = new QTabWidget;
    tabs->addTab(stack, tr("Stack"));
    tabs->addTab(breakpointsView, tr("Breakpoints"));
    assistantView = new AssistantView(assistant);
    tabs->addTab(assistantView, tr("Assistant"));
    bottom->addWidget(memory);
    bottom->addWidget(tabs);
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
                                    void (DebuggerWindow::*command)())
{
    QAction *action = new QAction(text, this);
    action->setShortcut(shortcut);
    action->setToolTip(QStringLiteral("%1 (%2)").arg(text, shortcut.toString(QKeySequence::NativeText)));
    connect(action, &QAction::triggered, this, command);
    addAction(action);
    return action;
}

void DebuggerWindow::runToCursor()
{
    runTo(disassembly->cursorAddress());
}

void DebuggerWindow::toggleBreakpointAtCursor()
{
    disassembly->toggleBreakpointAtCursor();
}

void DebuggerWindow::goToAddress()
{
    if (memory->hasFocus()) memory->askGoTo();
    else disassembly->askGoTo();
}

void DebuggerWindow::chooseSymbolFile()
{
    const QString directory = symbolsROMPath.isEmpty() ? QDir::currentPath()
                                                       : QFileInfo(symbolsROMPath).absolutePath();
    const QString path = QFileDialog::getOpenFileName(this, tr("Load Symbols"), directory,
                                                      tr("Symbol files (*.sym);;All files (*)"));
    if (!path.isEmpty()) loadSymbols(path);
}

void DebuggerWindow::registersEdited()
{
    disassembly->showPC(emulator->getCPUState().pc);
    stack->refresh();
}

// A write can change code, registers like LY, or the stack
void DebuggerWindow::memoryEdited()
{
    disassembly->viewport()->update();
    registers->refresh();
    stack->refresh();
}

void DebuggerWindow::showCode(uint16_t address)
{
    disassembly->goTo(address);
}

void DebuggerWindow::showMemory(uint16_t address)
{
    memory->goTo(address);
}

uint16_t DebuggerWindow::suggestedBreakpointAddress() const
{
    return disassembly->cursorAddress();
}

void DebuggerWindow::setEmulator(Emulator *newEmulator, const QString &romPath)
{
    // A tool waiting on the old game is over
    assistant.getTools().gameChanged();
    if (attached) debugger.attach(nullptr);
    attached = false;
    emulator = newEmulator;
    paused = false;
    frameStepPending = false;
    disassembly->setEmulator(emulator);
    registers->setEmulator(emulator);
    memory->setEmulator(emulator);
    stack->setEmulator(emulator);
    status->setText(emulator ? tr("Running") : tr("No game"));
    // After the status, so it can say how many labels it loaded
    if (emulator) loadSymbolsFor(romPath);
    assistant.loadRAMMap();
    assistantView->settingsChanged();
    breakpointsView->refresh();
    updateAttachment();
    if (emulator) disassembly->showPC(emulator->getCPUState().pc);
    updateActions();
}

void DebuggerWindow::updateAttachment()
{
    const bool needed = emulator && (windowOpen || paused || debugger.hasAnyBreakpoint());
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
    if (windowOpen && emulator && !paused) refreshTimer->start();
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
    if (listener) listener->debuggerResumed();
}

void DebuggerWindow::frameDone()
{
    if (frameStepPending)
    {
        frameStepPending = false;
        // Pause before the next frame's first instruction
        debugger.stepInto();
    }
    assistant.getTools().frameDone();
}

void DebuggerWindow::showPause()
{
    // Whatever paused it, a frame being stepped is over
    frameStepPending = false;
    paused = true;
    updateAttachment();
    if (!isVisible()) show();
    // A pause the assistant asked for leaves the focus in its tab
    const bool forAssistant = assistant.getTools().isWaiting();
    if (!forAssistant)
    {
        raise();
        activateWindow();
    }
    disassembly->showPC(emulator->getCPUState().pc);
    if (!forAssistant) disassembly->setFocus();
    refreshPanes();
    status->setText(pauseMessage());
    updateActions();
    assistant.getTools().paused();
}

QString DebuggerWindow::pauseDescription() const
{
    return paused ? pauseMessage() : tr("Running");
}

void DebuggerWindow::run()
{
    frameStepPending = false;
    debugger.run();
    resume(tr("Running"));
}

void DebuggerWindow::breakIn()
{
    debugger.pause();
    resume(tr("Breaking…"));
}

void DebuggerWindow::stepInto()
{
    debugger.stepInto();
    resume(tr("Stepping…"));
}

void DebuggerWindow::stepOver()
{
    debugger.stepOver();
    resume(tr("Stepping over…"));
}

void DebuggerWindow::stepOut()
{
    debugger.stepOut();
    resume(tr("Stepping out…"));
}

// Runs to the end of the frame, so its sound plays, and pauses at the start
// of the next one. Holding the key steps frame after frame.
void DebuggerWindow::stepFrame()
{
    frameStepPending = true;
    debugger.run();
    resume(tr("Running to the end of the frame…"));
}

void DebuggerWindow::runTo(uint16_t address)
{
    frameStepPending = false;
    debugger.runTo(address);
    resume(tr("Running to %1…").arg(hex::word(address)));
}

bool DebuggerWindow::resetGame()
{
    return listener && listener->resetFromDebugger();
}

void DebuggerWindow::stateChanged()
{
    refreshPanes();
    if (paused && emulator) disassembly->showPC(emulator->getCPUState().pc);
}

void DebuggerWindow::setLinked(bool linked)
{
    assistantView->setLinked(linked);
}

void DebuggerWindow::setAssistantSettings(const ChatSettings &settings)
{
    assistant.setSettings(settings);
    assistantView->settingsChanged();
}

QString DebuggerWindow::pauseMessage() const
{
    const QString pcPlace = places::current(debugger, emulator->getCPUState().pc);
    switch (debugger.pauseReason())
    {
        case PauseReason::Breakpoint: return tr("Paused at a breakpoint at %1").arg(pcPlace);
        case PauseReason::Watchpoint:
        {
            const WatchHit &hit = debugger.lastWatchHit();
            QString hitPlace = hex::word(hit.address);
            const std::string label = debugger.labelAt(hit.address);
            if (!label.empty()) hitPlace += QStringLiteral(" (%1)").arg(QString::fromStdString(label));
            const QString access = hit.write ? tr("wrote %1 to %2") : tr("read %1 from %2");
            return tr("Paused after the instruction at %1 %2")
                .arg(places::current(debugger, hit.pc), access.arg(QStringLiteral("$") + hex::byte(hit.value), hitPlace));
        }
        case PauseReason::Step:
        case PauseReason::Requested: return tr("Paused at %1").arg(pcPlace);
        case PauseReason::None: break;
    }
    return tr("Paused");
}

void DebuggerWindow::breakpointsChanged()
{
    updateAttachment();
    breakpointsView->refresh();
    disassembly->viewport()->update();
}

void DebuggerWindow::loadSymbolsFor(const QString &romPath)
{
    // Resetting the same game keeps whatever symbols were loaded for it
    if (romPath == symbolsROMPath) return;
    symbolsROMPath = romPath;
    debugger.getSymbols().clear();
    if (romPath.isEmpty()) return;
    const QFileInfo rom(romPath);
    const QString path = rom.absoluteDir().filePath(rom.completeBaseName() + QStringLiteral(".sym"));
    if (QFileInfo::exists(path)) loadSymbols(path);
}

void DebuggerWindow::loadSymbols(const QString &path)
{
    if (!debugger.getSymbols().load(path.toStdString()))
    {
        status->setText(tr("Could not read %1").arg(QDir::toNativeSeparators(path)));
        return;
    }
    status->setText(tr("Loaded %n label(s) from %1", nullptr, static_cast<int>(debugger.getSymbols().size()))
                        .arg(QFileInfo(path).fileName()));
    breakpointsView->refresh();
    refreshPanes();
}

void DebuggerWindow::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (event->spontaneous()) return; // Restored from minimized
    windowOpen = true;
    updateAttachment();
    if (emulator && !paused) disassembly->showPC(emulator->getCPUState().pc);
    refreshPanes();
    updateActions();
}

// Closing the window lets a paused game go on, since nothing else could
void DebuggerWindow::closeEvent(QCloseEvent *event)
{
    // The assistant works through this window, so it stops with it
    assistant.stop();
    windowOpen = false;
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
