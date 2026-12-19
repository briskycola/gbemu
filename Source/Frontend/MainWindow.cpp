#include "Frontend/MainWindow.hpp"
#include "Core/Emulator.hpp"
#include "Core/IO/LinkCable.hpp"
#include "Core/Common/File.hpp"
#include "Core/Video/FrameBuffer.hpp"
#include "Frontend/Debugger/DebuggerWindow.hpp"
#include "Frontend/ScreenWidget.hpp"
#include "Frontend/SerialWindow.hpp"
#include "Frontend/TcpLinkCable.hpp"
#include <QAction>
#include <QApplication>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHostAddress>
#include <QIODevice>
#include <QInputDialog>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMediaDevices>
#include <QMenuBar>
#include <QMessageBox>
#include <QNetworkInterface>
#include <QPixmap>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QStringList>
#include <QTimer>
#include <algorithm>
#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <utility>

std::string MainWindow::getSaveFilename(const std::string &filename) { return filename + ".battery"; }

bool MainWindow::writeFile(const QString &filename, const std::vector<uint8_t> &data)
{
    QSaveFile file(filename);
    // Where only the file itself can be written, not its folder, write it in place
    file.setDirectWriteFallback(true);
    if (!file.open(QIODevice::WriteOnly)) return false;
    file.write(reinterpret_cast<const char *>(data.data()), static_cast<qint64>(data.size()));
    return file.commit();
}

bool MainWindow::saveBattery()
{
    if (!emulator) return true;
    // Only cartridges with a battery keep anything when switched off
    const std::vector<uint8_t> saveData = emulator->getSaveData();
    if (saveData.empty()) return true;
    const std::vector<uint8_t> &ram = emulator->getCartridgeRAM();
    if (!writeFile(QString::fromStdString(getSaveFilename(currentROMPath)), saveData)) return ram == savedRAM;
    savedRAM = ram;
    unsavedChecks = 0;
    autosaveFailed = false;
    return true;
}

bool MainWindow::saveBatteryOrAsk()
{
    if (saveBattery()) return true;
    const QString filename = QString::fromStdString(getSaveFilename(currentROMPath));
    return QMessageBox::warning(this, tr("bitrex"),
        tr("Could not write the game's save to %1\n\nContinue without saving? "
           "The game's unsaved progress will be lost.").arg(QDir::toNativeSeparators(filename)),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
}

// A game takes a while to write its save, and half of one is no use, so this
// waits until the RAM is the same for two checks in a row. Some games use
// their RAM all the time, so it doesn't wait forever.
void MainWindow::autosaveBattery()
{
    if (!emulator || !emulator->getCartridgeInfo().hasBattery) return;
    const std::vector<uint8_t> &ram = emulator->getCartridgeRAM();
    if (ram == savedRAM)
    {
        unsavedChecks = 0;
        return;
    }
    const bool settled = ram == checkedRAM;
    checkedRAM = ram;
    unsavedChecks++;
    if (!settled && unsavedChecks < mainwindow::MAX_UNSAVED_CHECKS) return;
    if (saveBattery() || autosaveFailed) return;
    // It is tried again at each check, but only mentioned once
    autosaveFailed = true;
    screen->showMessage(tr("Could not write the game's save"));
}

std::vector<uint8_t> MainWindow::loadBatterySave(const std::string &filename)
{
    QFile file(QString::fromStdString(getSaveFilename(filename)));
    if (!file.exists()) return {};
    if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error("its save, " + getSaveFilename(filename) + ", can't be read");
    const QByteArray saveData = file.readAll();
    if (file.error() != QFileDevice::NoError)
        throw std::runtime_error("its save, " + getSaveFilename(filename) + ", can't be read");
    return std::vector<uint8_t>(saveData.begin(), saveData.end());
}

QString MainWindow::getSaveStateFilename(const std::string &romPath)
{
    return QString::fromStdString(romPath) + QStringLiteral(".savestate");
}

void MainWindow::setUpSaveStates(QMenu *menu)
{
    saveStateAction = menu->addAction(tr("&Save State"));
    saveStateAction->setShortcut(Qt::CTRL | Qt::Key_S);
    connect(saveStateAction, &QAction::triggered, this, &MainWindow::saveGameState);
    loadStateAction = menu->addAction(tr("&Load State"));
    loadStateAction->setShortcut(Qt::CTRL | Qt::Key_L);
    connect(loadStateAction, &QAction::triggered, this, &MainWindow::loadGameState);
    saveStateAsAction = menu->addAction(tr("Save State &As..."));
    connect(saveStateAsAction, &QAction::triggered, this, &MainWindow::saveStateAsDialog);
    loadStateFromAction = menu->addAction(tr("Load State &From..."));
    connect(loadStateFromAction, &QAction::triggered, this, &MainWindow::loadStateFromDialog);
    updateSaveStateActions();
}

void MainWindow::updateSaveStateActions()
{
    const bool gameOpen = emulator != nullptr;
    saveStateAction->setEnabled(gameOpen);
    loadStateAction->setEnabled(gameOpen);
    saveStateAsAction->setEnabled(gameOpen);
    loadStateFromAction->setEnabled(gameOpen);
}

// Loading a state would leave the other player's game out of step with this
// one. The debugger can stop in the middle of a frame, and states are made
// between frames.
bool MainWindow::canUseSaveStates()
{
    if (!emulator) return false;
    if (link->isConnected())
    {
        screen->showMessage(tr("Save states are off while linked to another player"));
        return false;
    }
    if (debuggerWindow->isPaused() || emulator->inFrame())
    {
        screen->showMessage(tr("Resume the game in the debugger to use save states"));
        return false;
    }
    return true;
}

void MainWindow::saveStateTo(const QString &filename)
{
    const std::vector<uint8_t> state = emulator->saveState();
    if (!writeFile(filename, state))
    {
        showError(tr("Could not save the state to %1").arg(QDir::toNativeSeparators(filename)));
        return;
    }
    screen->showMessage(tr("State saved"));
}

void MainWindow::loadStateFrom(const QString &filename)
{
    const std::vector<uint8_t> state = readFile(filename.toStdString());
    if (state.empty())
    {
        showError(tr("Could not read the save state %1").arg(QDir::toNativeSeparators(filename)));
        return;
    }
    try
    {
        emulator->loadState(state);
    }
    catch (const std::runtime_error &error)
    {
        showError(tr("Could not load the save state: %1").arg(QString::fromStdString(error.what())));
        return;
    }
    // Show the state's picture straight away, even while paused, and drop
    // the sound from before it
    screen->updateFrame(emulator->currentFrame());
    pendingAudio.clear();
    debuggerWindow->stateChanged();
    screen->showMessage(tr("State loaded"));
}

void MainWindow::saveStateAsDialog()
{
    if (!canUseSaveStates()) return;
    const QString filename = QFileDialog::getSaveFileName(
        this, tr("Save State"), getSaveStateFilename(currentROMPath), tr("bitrex save states (*.savestate)"));
    // The dialog took a moment, in which the game may have been linked
    if (!filename.isEmpty() && canUseSaveStates()) saveStateTo(filename);
}

void MainWindow::loadStateFromDialog()
{
    if (!canUseSaveStates()) return;
    const QString filename = QFileDialog::getOpenFileName(
        this, tr("Load State"), getSaveStateFilename(currentROMPath),
        tr("bitrex save states (*.savestate);;All files (*)"));
    if (!filename.isEmpty() && canUseSaveStates()) loadStateFrom(filename);
}

void MainWindow::openSettings(SettingsDialog::Page page)
{
    SettingsDialog dialog(settings, *this, this);
    dialog.showPage(page);
    dialog.exec();
}

bool MainWindow::applySettings(const Settings &newSettings)
{
    if (newSettings == settings) return true;
    if (!newSettings.save())
    {
        showError(tr("Could not save the settings to %1")
            .arg(QDir::toNativeSeparators(Settings::filePath())));
        return false;
    }
    const bool restart = settings.needsRestart(newSettings);
    const bool resized = settings.windowScale != newSettings.windowScale;
    const bool newAudioDevice = settings.audioDevice != newSettings.audioDevice;
    settings = newSettings;

    // Video and audio settings take effect straight away
    screen->applySettings(settings);
    if (resized) resizeToScale(settings.windowScale);
    if (newAudioDevice) setUpAudioOutput();
    else applyVolume();
    debuggerWindow->setAssistantSettings(settings.assistant);

    if (restart && offerRestartOnApply) offerRestart();
    return true;
}

void MainWindow::resizeToScale(int scale)
{
    if (isFullScreen() || isMaximized()) return;
    // The menu bar's real height is only known once the window is shown,
    // and with display scaling it can differ from its size hint
    const int menuHeight = isVisible() ? height() - screen->height() : menuBar()->sizeHint().height();
    resize(common::GAMEBOY_WIDTH * scale, common::GAMEBOY_HEIGHT * scale + menuHeight);
}

// Full screen shows only the picture; the menu shortcuts keep working
void MainWindow::setFullScreen(bool fullScreen)
{
    if (fullScreen == isFullScreen()) return;
    menuBar()->setVisible(!fullScreen);
    if (fullScreen) showFullScreen();
    else showNormal();
    fullScreenAction->setChecked(fullScreen);
}

// Keys the game doesn't use reach the window: Escape leaves full screen
void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape && isFullScreen())
    {
        setFullScreen(false);
        event->accept();
        return;
    }
    QMainWindow::keyPressEvent(event);
}

// Emulation settings only take effect when a game starts, so offer to restart the running one
void MainWindow::offerRestart()
{
    if (!emulator) return;
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("bitrex"), tr("Restart the current game to use the new settings?"));
    if (answer == QMessageBox::Yes && confirmUnplug()) openROM(QString::fromStdString(currentROMPath));
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), settings(Settings::load())
{
    setWindowTitle("bitrex");
    screen = new ScreenWidget(this);
    screen->applySettings(settings);
    setCentralWidget(screen);

    // Use the same compact menu bar padding on every platform
    // (top, right, bottom, left).
    menuBar()->setStyleSheet("QMenuBar::item { padding: 3px 8px 2px 8px; }");
    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));
    QAction *openAction = fileMenu->addAction(tr("&Open ROM..."));
    openAction->setShortcut(QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, &MainWindow::openROMDialog);
    QAction *closeAction = fileMenu->addAction(tr("&Close ROM"));
    connect(closeAction, &QAction::triggered, this, &MainWindow::askToCloseROM);
    // macOS moves Exit to the app menu, as Quit bitrex
#ifndef Q_OS_MACOS
    fileMenu->addSeparator();
#endif
    QAction *exitAction = fileMenu->addAction(tr("E&xit"));
    exitAction->setShortcut(QKeySequence::Quit);
    exitAction->setMenuRole(QAction::QuitRole);
    connect(exitAction, &QAction::triggered, qApp, &QApplication::quit);

    QMenu *emulationMenu = menuBar()->addMenu(tr("&Emulation"));
    pauseAction = emulationMenu->addAction(tr("&Pause"));
    pauseAction->setCheckable(true);
    pauseAction->setShortcut(Qt::CTRL | Qt::Key_P);
    connect(pauseAction, &QAction::toggled, this, &MainWindow::pauseToggled);
    QAction *resetAction = emulationMenu->addAction(tr("&Reset"));
    resetAction->setShortcut(Qt::CTRL | Qt::Key_R);
    connect(resetAction, &QAction::triggered, this, &MainWindow::resetGame);
    emulationMenu->addSeparator();
    setUpSaveStates(emulationMenu);

    QMenu *viewMenu = menuBar()->addMenu(tr("&View"));
    fullScreenAction = viewMenu->addAction(tr("&Full Screen"));
    fullScreenAction->setCheckable(true);
    fullScreenAction->setShortcut(QKeySequence::FullScreen);
    connect(fullScreenAction, &QAction::triggered, this, &MainWindow::setFullScreen);
    serialWindow = new SerialWindow(this);
    QAction *serialAction = viewMenu->addAction(tr("&Serial"));
    connect(serialAction, &QAction::triggered, this, &MainWindow::showSerialWindow);
    debuggerWindow = new DebuggerWindow(this);
    debuggerWindow->setListener(this);
    debuggerWindow->setAssistantSettings(settings.assistant);
    QAction *debuggerAction = viewMenu->addAction(tr("&Debugger"));
    debuggerAction->setShortcut(Qt::Key_F12);
    connect(debuggerAction, &QAction::triggered, this, &MainWindow::showDebuggerWindow);

    setUpLink(menuBar()->addMenu(tr("&Link")));

    // The menu bar is hidden in full screen, so the window holds the shortcuts too
    addAction(fullScreenAction);
    addAction(pauseAction);
    addAction(resetAction);
    addAction(saveStateAction);
    addAction(loadStateAction);
    addAction(debuggerAction);

    // macOS moves Settings to the app menu, so there it doesn't get a menu
    // of its own, which would be left empty
#ifdef Q_OS_MACOS
    QMenu *settingsMenu = fileMenu;
#else
    QMenu *settingsMenu = menuBar()->addMenu(tr("&Settings"));
#endif
    QAction *settingsAction = settingsMenu->addAction(tr("&Settings..."));
    settingsAction->setShortcut(QKeySequence::Preferences);
    settingsAction->setMenuRole(QAction::PreferencesRole);
    connect(settingsAction, &QAction::triggered, this, &MainWindow::openEmulationSettings);

    // macOS moves About to the app menu
#ifdef Q_OS_MACOS
    QMenu *helpMenu = fileMenu;
#else
    QMenu *helpMenu = menuBar()->addMenu(tr("&Help"));
#endif
    QAction *aboutAction = helpMenu->addAction(tr("&About bitrex"));
    aboutAction->setMenuRole(QAction::AboutRole);
    connect(aboutAction, &QAction::triggered, this, &MainWindow::showAbout);

    resizeToScale(settings.windowScale);
    // Size it again once it is on screen, from the menu bar's real height
    QTimer::singleShot(0, this, &MainWindow::resizeToSettingsScale);

    setUpAudioOutput();
    // Follow device changes: a new system default (e.g. headphones plugged
    // in), or the chosen device being unplugged or plugged back in
    mediaDevices = new QMediaDevices(this);
    connect(mediaDevices, &QMediaDevices::audioOutputsChanged, this, &MainWindow::audioDevicesChanged);

    timer = new QTimer(this);
    timer->setTimerType(Qt::PreciseTimer);
    connect(timer, &QTimer::timeout, this, &MainWindow::runFrame);
    frameClock.start();
    timer->start(1);

    batteryTimer = new QTimer(this);
    connect(batteryTimer, &QTimer::timeout, this, &MainWindow::autosaveBattery);
    batteryTimer->start(mainwindow::BATTERY_CHECK_MILLISECONDS);
}

void MainWindow::frameFinished(const FrameBuffer &frame)
{
    screen->updateFrame(frame);
}

void MainWindow::audioStateChanged(QAudio::State state)
{
    if (state == QAudio::StoppedState && audioSink->error() != QAudio::NoError)
        qWarning() << "Audio output stopped with error:" << audioSink->error();
}

void MainWindow::audioDevicesChanged()
{
    if (chosenAudioDevice().id() != audioDeviceId) setUpAudioOutput();
}

void MainWindow::openEmulationSettings()
{
    openSettings(SettingsDialog::Page::Emulation);
}

void MainWindow::resizeToSettingsScale()
{
    resizeToScale(settings.windowScale);
}

void MainWindow::showSerialWindow()
{
    serialWindow->show();
    serialWindow->raise();
    serialWindow->activateWindow();
}

void MainWindow::showDebuggerWindow()
{
    debuggerWindow->show();
    debuggerWindow->raise();
    debuggerWindow->activateWindow();
}

void MainWindow::showAbout()
{
    QMessageBox about(this);
    about.setWindowTitle(tr("About bitrex"));
    about.setIconPixmap(QPixmap(QStringLiteral(":/icons/bitrex-64.png")));
    about.setTextFormat(Qt::RichText);
    about.setText(tr("<h3>bitrex %1</h3><p>A Game Boy and Game Boy Color emulator</p>")
                      .arg(QCoreApplication::applicationVersion()));
    about.setInformativeText(tr(
        "<p>Logo designed by Riley White</p>"
        "<p>Free software under the GNU General Public License v3.0, with no warranty</p>"
        "<p>Made with Qt %1</p>"
        "<p><a href=\"%2\">%2</a></p>")
        .arg(QString::fromLatin1(qVersion()), QStringLiteral("https://github.com/briskycola/gbemu")));
    about.exec();
}

void MainWindow::askToCloseROM()
{
    if (confirmUnplug() && saveBatteryOrAsk()) closeROM();
}

// Linked players pause together
void MainWindow::pauseToggled(bool paused)
{
    pausedByPartner = false;
    link->sendPause(paused);
    updateWindowTitle();
}

void MainWindow::askToUnplug()
{
    if (confirmUnplug()) link->unplug();
}

void MainWindow::partnerChanged()
{
    updateLinkMenu();
    if (link->linkCable().hasPartner()) showLinkMessage(tr("The other player is ready"));
}

void MainWindow::partnerPaused(bool paused)
{
    if (pauseAction->isChecked() == paused) return;
    // Don't send it back
    const QSignalBlocker pauseSignalBlocker(pauseAction);
    pauseAction->setChecked(paused);
    pausedByPartner = paused;
    showLinkMessage(paused ? tr("The other player paused") : tr("The other player resumed"));
    updateWindowTitle();
}

void MainWindow::linkDataReceived()
{
    runFrame();
}

bool MainWindow::resetGame()
{
    if (!emulator || !confirmUnplug()) return false;
    return openROM(QString::fromStdString(currentROMPath));
}

void MainWindow::debuggerResumed()
{
    if (pauseAction->isChecked()) pauseAction->setChecked(false);
    updateWindowTitle();
}

bool MainWindow::resetFromDebugger()
{
    return resetGame();
}

void MainWindow::saveGameState()
{
    if (canUseSaveStates()) saveStateTo(getSaveStateFilename(currentROMPath));
}

void MainWindow::loadGameState()
{
    if (!canUseSaveStates()) return;
    const QString filename = getSaveStateFilename(currentROMPath);
    if (QFileInfo(filename).isFile()) loadStateFrom(filename);
    else screen->showMessage(tr("No save state yet\nSave one with Emulation > Save State"));
}

MainWindow::~MainWindow()
{
    timer->stop();
    link->unplug();
    closeROM();
    if (audioSink) audioSink->stop();
}

// The output chosen in the settings while it is connected, otherwise the
// system default
QAudioDevice MainWindow::chosenAudioDevice() const
{
    if (!settings.audioDevice.isEmpty())
    {
        for (const QAudioDevice &device : QMediaDevices::audioOutputs())
            if (QString::fromUtf8(device.id()) == settings.audioDevice) return device;
    }
    return QMediaDevices::defaultAudioOutput();
}

// The volume setting, as the sink's linear gain. The slider follows how
// loud it sounds, so it is converted from a logarithmic scale.
void MainWindow::applyVolume()
{
    if (!audioSink) return;
    const float volume = settings.muted ? 0.0f : static_cast<float>(settings.volume) / audio::MAX_VOLUME;
    audioSink->setVolume(QAudio::convertVolume(volume, QAudio::LogarithmicVolumeScale, QAudio::LinearVolumeScale));
}

// (Re)creates the audio sink on the chosen output device.
// Playback restarts from the queued samples on the next frame.
void MainWindow::setUpAudioOutput()
{
    if (audioSink) audioSink->stop();
    audioSink.reset();
    audioOutput = nullptr;
    audioStarted = false;

    const QAudioDevice audioDevice = chosenAudioDevice();
    audioDeviceId = audioDevice.id();
    QAudioFormat format;
    format.setSampleRate(apu::AUDIO_SAMPLE_RATE);
    format.setChannelCount(mainwindow::AUDIO_CHANNELS);
    format.setSampleFormat(QAudioFormat::Int16);
    if (audioDevice.isNull())
    {
        qWarning() << "No audio output device is available";
        return;
    }
    if (!audioDevice.isFormatSupported(format))
    {
        qWarning() << audioDevice.description() << "does not support 48 kHz, stereo, signed 16-bit audio";
        return;
    }
    audioSink = std::make_unique<QAudioSink>(audioDevice, format, this);
    audioSink->setBufferSize(apu::AUDIO_SAMPLE_RATE / 10 * mainwindow::AUDIO_CHANNELS * sizeof(int16_t));
    applyVolume();
    connect(audioSink.get(), &QAudioSink::stateChanged, this, &MainWindow::audioStateChanged);
}

void MainWindow::showError(const QString &message)
{
    QMessageBox::critical(this, tr("bitrex"), message);
}

// The emulator hit a state it can't continue from. The game's save is
// written first, since its RAM is still intact, then the error is shown and
// bitrex closes when it is dismissed.
void MainWindow::fatalError(const QString &message)
{
    timer->stop();
    if (audioSink) audioSink->stop();

    QString text = tr("bitrex ran into an error it can't recover from and has to close.\n\n%1").arg(message);
    if (emulator)
    {
        if (!saveBattery()) text += tr("\n\nThe game's save could not be written.");
        else if (!emulator->getSaveData().empty()) text += tr("\n\nThe game's save was written before closing.");
        // Closing the window must not run or save it again
        link->unplug();
        link->linkCable().gameStopped();
        screen->setEmulator(nullptr);
        debuggerWindow->setEmulator(nullptr);
        emulator.reset();
    }

    QMessageBox::critical(this, tr("bitrex"), text);
    QApplication::exit(EXIT_FAILURE);
}

// An exception that nothing caught, even one passing through Qt's event
// loop, ends the program here. Say why before it does.
void MainWindow::reportUncaughtException()
{
    QString message = tr("An unknown error occurred.");
    try
    {
        if (std::current_exception()) std::rethrow_exception(std::current_exception());
    }
    catch (const std::exception &error)
    {
        message = QString::fromStdString(error.what());
    }
    catch (...)
    {
    }
    QMessageBox::critical(nullptr, tr("bitrex"),
        tr("bitrex ran into an error it can't recover from and has to close.\n\n%1").arg(message));
    std::abort();
}

void MainWindow::closeROM()
{
    if (!emulator) return;
    saveBattery();
    link->linkCable().gameStopped();
    link->sendPending();
    debuggerWindow->setEmulator(nullptr);
    emulator.reset();
    currentROMPath.clear();
    if (audioSink) audioSink->stop();
    audioOutput = nullptr;
    audioStarted = false;
    pendingAudio.clear();
    screen->setEmulator(nullptr);
    screen->clear();
    updateSaveStateActions();
    updateWindowTitle();
}

// "bitrex - game.gb", with "(Paused)" while paused
void MainWindow::updateWindowTitle()
{
    QString title = currentROMPath.empty()
        ? tr("bitrex") : tr("bitrex - %1").arg(QFileInfo(QString::fromStdString(currentROMPath)).fileName());
    if (pauseAction->isChecked()) title += pausedByPartner ? tr(" (Paused by the other player)") : tr(" (Paused)");
    if (debuggerWindow->isPaused()) title += tr(" (Paused in the debugger)");
    if (link->isConnected()) title += tr(" (Linked)");
    setWindowTitle(title);
}

bool MainWindow::openROM(const QString &filename)
{
    const std::string path = filename.toStdString();
    const std::vector<uint8_t> romData = readFile(path);
    if (romData.size() < mainwindow::MINIMUM_ROM_SIZE)
    {
        showError(tr("Could not load ROM: %1").arg(filename));
        return false;
    }
    if (!saveBatteryOrAsk()) return false;

    std::unique_ptr<Emulator> newEmulator;
    Console console = Console::GameBoy;
    try
    {
        // Run the boot ROM of the console this game will be emulated on,
        // asking for it the first time it is needed
        const HardwareModel model = settings.hardwareModel;
        console = Emulator::consoleFor(romData, model);
        if (!QFileInfo(settings.bootROM(console)).isFile())
        {
            const QString name = Settings::consoleName(console);
            const QMessageBox::StandardButton answer = QMessageBox::question(
                this, tr("bitrex"),
                tr("This game needs the %1 BIOS, and none has been chosen yet "
                   "(or the chosen file is missing).\n\nOpen Settings to choose it now?").arg(name));
            if (answer != QMessageBox::Yes) return false;

            // The game is about to start, so don't offer to restart the old one
            offerRestartOnApply = false;
            openSettings(SettingsDialog::Page::BIOS);
            offerRestartOnApply = true;
            if (!QFileInfo(settings.bootROM(console)).isFile()) return false;
        }
        newEmulator = std::make_unique<Emulator>(romData, loadBatterySave(path),
                                                 readFile(settings.bootROM(console).toStdString()), model);
    }
    catch (const std::exception &error)
    {
        showError(tr("Could not load ROM: %1").arg(QString::fromStdString(error.what())));
        return false;
    }

    closeROM();
    emulator = std::move(newEmulator);
    currentROMPath = path;
    savedRAM = emulator->getCartridgeRAM();
    checkedRAM = savedRAM;
    unsavedChecks = 0;
    autosaveFailed = false;
    debuggerWindow->setEmulator(emulator.get(), filename);
    screen->setEmulator(emulator.get());
    // Only an original Game Boy shows plain shades, which can be recolored
    screen->setRecolorShades(console == Console::GameBoy);
    screen->clear();
    serialWindow->clear();
    QString message = describeGame(emulator->getCartridgeInfo(), console);
    if (console != Console::SuperGameBoy)
    {
        emulator->connectLinkCable(&link->linkCable());
        link->linkCable().gameStarted();
        link->sendPending();
    }
    else if (link->isConnected()) message += tr("\nThe Super Game Boy has no link cable port");
    linkWait.invalidate();
    screen->showMessage(message);
    updateLinkMenu();
    updateSaveStateActions();
    updateWindowTitle();
    screen->setFocus();
    return true;
}

// What the cartridge header says, in Pan Docs' terms, e.g.
//   POKEMON BLUE
//   Super Game Boy · MBC3+RAM+BATTERY
//   ROM 1 MiB (64 banks) · RAM 32 KiB
// https://gbdev.io/pandocs/The_Cartridge_Header.html
QString MainWindow::describeGame(const CartridgeInfo &cartridgeInfo, Console console)
{
    // The title is padded with zero bytes, and may hold other non-text bytes
    QString title;
    for (const char character : cartridgeInfo.title)
        if (character >= ' ' && character <= '~') title += QChar(character);
    title = title.trimmed();
    if (title.isEmpty()) title = tr("Untitled");
    if (cartridgeInfo.version != 0) title += tr(" (version %1)").arg(cartridgeInfo.version);

    // The cartridge type as Pan Docs lists it, e.g. MBC5+RUMBLE+RAM+BATTERY
    const QString hardware = QString::fromStdString(cartridgeTypeName(cartridgeInfo.typeCode));

    QString sizes = tr("ROM %1").arg(QString::fromStdString(describeROM(cartridgeInfo.romSize)));
    if (cartridgeInfo.ramSize != RAMSize::None) sizes += tr(" · RAM %1").arg(QString::fromStdString(describeRAM(cartridgeInfo.ramSize)));

    return title + '\n' + Settings::consoleName(console) + QStringLiteral(" · ") + hardware + '\n' + sizes;
}

void MainWindow::openROMDialog()
{
    const QString directory = currentROMPath.empty()
        ? QDir::currentPath() : QFileInfo(QString::fromStdString(currentROMPath)).absolutePath();
    const QString filename = QFileDialog::getOpenFileName(
        this, tr("Open ROM"), directory,
        tr("Game Boy ROMs (*.gb *.gbc *.sgb);;All files (*)"));
    if (!filename.isEmpty() && confirmUnplug()) openROM(filename);
}

// Called often, by the timer and when link cable data arrives. Runs a frame
// once it is due. A frame that has to wait for the other Game Boy is left
// unfinished, and goes on in a later call; nothing here ever blocks.
//
//   FrameDone       show it, and time the next one
//   LinkAnswered    we were the slave: send the reply, then go on if a frame
//                   is due
//   WaitingForLink  we are the master waiting for a reply, or too far ahead:
//                   leave. TcpLinkCable calls onReceived when there is news.
//   Paused          the debugger stopped before an instruction: show it, and
//                   run nothing until a debugger command says to go on
//
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html
void MainWindow::runFrame()
{
    if (!emulator || runningFrame || pauseAction->isChecked() || debuggerWindow->isPaused()) return;
    // The other player's game can't go on without this one. The debugger's
    // window counts as the game's, so stepping there runs it.
    const bool linked = link->isConnected();
    if (!linked && settings.pauseInBackground && !isActiveWindow() && !debuggerWindow->isActiveWindow()) return;

    LinkCable &cable = link->linkCable();
    const qint64 now = frameClock.nsecsElapsed();
    const bool due = now >= nextFrameDeadline;
    // The other game waits for an answer, so run up to there early
    if (!due && !cable.hasIncoming()) return;
    if (nextFrameDeadline == 0) nextFrameDeadline = now;

    // Fast-forward runs frames more often, and is silent: its sound would
    // come out sped up and chopped
    const bool fastForwarding = screen->isFastForwarding() && !linked;

    runningFrame = true;
    try
    {
        bool runAgain = true;
        while (runAgain)
        {
            const RunResult result = emulator->runFrame(*this);
            serialWindow->append(emulator->takeSerialOutput());
            if (result == RunResult::FrameDone)
            {
                finishFrame(fastForwarding);
                debuggerWindow->frameDone();
            }

            // Tell the other side how far this game is while that matters
            if (cable.inUse() && result != RunResult::LinkAnswered) cable.sendClock();
            link->sendPending();

            switch (result)
            {
                case RunResult::FrameDone: runAgain = !due && cable.hasIncoming(); break;
                case RunResult::LinkAnswered: runAgain = due; break;
                case RunResult::WaitingForLink: runAgain = false; break;
                case RunResult::Paused:
                    runAgain = false;
                    debuggerWindow->showPause();
                    updateWindowTitle();
                    break;
            }

            if (result != RunResult::WaitingForLink)
            {
                linkWait.invalidate();
                linkWaitShown = false;
            }
            else if (!linkWait.isValid()) linkWait.start();
            else if (!linkWaitShown && linkWait.elapsed() > mainwindow::LINK_WAIT_MILLISECONDS)
            {
                linkWaitShown = true;
                showLinkMessage(tr("Waiting for the other player"));
            }
        }
    }
    catch (const std::exception &error)
    {
        fatalError(QString::fromStdString(error.what()));
    }
    runningFrame = false;
}

void MainWindow::finishFrame(bool fastForwarding)
{
    const int speed = fastForwarding ? settings.fastForwardSpeed : 1;
    std::vector<int16_t> newSamples = emulator->takeAudioSamples();
    if (!newSamples.empty() && !fastForwarding)
    {
        pendingAudio.insert(pendingAudio.end(), newSamples.begin(), newSamples.end());
        const size_t maxSamples = mainwindow::MAX_QUEUED_AUDIO_BYTES / sizeof(int16_t);
        if (pendingAudio.size() > maxSamples)
            pendingAudio.erase(pendingAudio.begin(), pendingAudio.end() - maxSamples);
    }
    // Start with a small cushion so the sink does not enter an
    // underrun state before the next emulation frame arrives.
    if (!audioStarted && audioSink && pendingAudio.size() >= apu::AUDIO_SAMPLE_RATE / 20 * mainwindow::AUDIO_CHANNELS)
    {
        audioOutput = audioSink->start();
        audioStarted = true;
        if (audioSink->error() != QAudio::NoError)
            qWarning() << "Unable to start audio output:" << audioSink->error();
    }
    if (audioStarted && audioOutput && !pendingAudio.empty())
    {
        const qint64 bytesAvailable = audioSink->bytesFree();
        const qint64 bytesPending = static_cast<qint64>(pendingAudio.size() * sizeof(int16_t));
        const qint64 audioFrameBytes = mainwindow::AUDIO_CHANNELS * sizeof(int16_t);
        const qint64 bytesToWrite = (std::min(bytesAvailable, bytesPending) / audioFrameBytes)
            * audioFrameBytes;
        if (bytesToWrite > 0)
        {
            const qint64 bytesWritten = audioOutput->write(
                reinterpret_cast<const char *>(pendingAudio.data()), bytesToWrite);
            if (bytesWritten > 0)
                pendingAudio.erase(pendingAudio.begin(),
                    pendingAudio.begin() + bytesWritten / sizeof(int16_t));
        }
    }
    // A frame lasts CLOCKS_PER_FRAME clocks of the console, whose clock
    // runs 2.41% fast on the Super Game Boy
    const qint64 framePeriod = (1'000'000'000LL * ppu::CLOCKS_PER_FRAME) / emulator->clockRate() / speed;
    nextFrameDeadline += framePeriod;
    // Do not run a burst of catch-up frames after a dialog or a slow frame.
    if (nextFrameDeadline <= frameClock.nsecsElapsed())
        nextFrameDeadline = frameClock.nsecsElapsed() + framePeriod;
}

// Fills the Link menu and connects what the cable reports to the window. The
// cable belongs to the window rather than the emulator, so like a real one it
// stays plugged in while games are switched.
void MainWindow::setUpLink(QMenu *menu)
{
    link = std::make_unique<TcpLinkCable>();
    linkStatusAction = menu->addAction(QString());
    linkStatusAction->setEnabled(false);
    menu->addSeparator();
    hostAction = menu->addAction(tr("&Host..."));
    connect(hostAction, &QAction::triggered, this, &MainWindow::hostLink);
    joinAction = menu->addAction(tr("&Join..."));
    connect(joinAction, &QAction::triggered, this, &MainWindow::joinLink);
    unplugAction = menu->addAction(tr("&Disconnect"));
    connect(unplugAction, &QAction::triggered, this, &MainWindow::askToUnplug);
    connect(menu, &QMenu::aboutToShow, this, &MainWindow::updateLinkMenu);

    link->setListener(this);
    updateLinkMenu();
}

void MainWindow::hostLink()
{
    bool accepted = false;
    const int port = QInputDialog::getInt(this, tr("Host"), tr("Port to wait on:"),
                                          tcp_link::DEFAULT_PORT, 1, 65535, 1, &accepted);
    if (!accepted) return;
    if (!link->host(static_cast<quint16>(port)))
    {
        showError(tr("Could not wait for a player on port %1. Another program may be using it.").arg(port));
        return;
    }

    // What the other player has to type
    QStringList addresses;
    for (const QHostAddress &address : QNetworkInterface::allAddresses())
        if (!address.isLoopback() && address.protocol() == QAbstractSocket::IPv4Protocol) addresses << address.toString();
    if (!addresses.isEmpty())
        showLinkMessage(tr("Waiting for a player to join\nAddress: %1\nPort: %2").arg(addresses.join(tr(" or "))).arg(port));
}

void MainWindow::joinLink()
{
    bool accepted = false;
    const QString address = QInputDialog::getText(this, tr("Join"), tr("The host's address:"), QLineEdit::Normal,
                                                  QStringLiteral("127.0.0.1"), &accepted).trimmed();
    if (!accepted || address.isEmpty()) return;
    const int port = QInputDialog::getInt(this, tr("Join"), tr("The host's port:"),
                                          tcp_link::DEFAULT_PORT, 1, 65535, 1, &accepted);
    if (accepted) link->join(address, static_cast<quint16>(port));
}

void MainWindow::linkStateChanged(const QString &message)
{
    QString text = message;
    if (link->isConnected())
    {
        if (!emulator) text += tr("\nOpen a game to play");
        // A game that is already paused pauses the other one
        if (pauseAction->isChecked()) link->sendPause(true);
    }
    else if (pausedByPartner)
    {
        // Nobody is left to resume it
        pauseAction->setChecked(false);
    }
    showLinkMessage(text);
    updateLinkMenu();
    updateWindowTitle();
}

void MainWindow::updateLinkMenu()
{
    const bool unplugged = link->currentState() == LinkState::Unplugged;
    // Waiting for a player counts: one could connect at any moment
    debuggerWindow->setLinked(!unplugged);
    hostAction->setEnabled(unplugged);
    joinAction->setEnabled(unplugged);
    unplugAction->setEnabled(!unplugged);

    QString status;
    switch (link->currentState())
    {
        case LinkState::Unplugged: status = tr("Not connected"); break;
        case LinkState::Hosting: status = tr("Waiting for a player"); break;
        case LinkState::Joining: status = tr("Connecting"); break;
        case LinkState::Connected:
            if (link->linkCable().inUse()) status = tr("Connected, exchanging data");
            else if (link->linkCable().hasPartner()) status = tr("Connected, idle");
            else status = emulator ? tr("Connected, the other player has no game open")
                                   : tr("Connected, no game open");
            break;
    }
    linkStatusAction->setText(status);
}

void MainWindow::showLinkMessage(const QString &message)
{
    // Messages are drawn over the picture, so there has to be one
    if (!emulator) screen->clear();
    screen->showMessage(message);
}

// Games write their save during a trade, so cutting it off can damage it, just
// as pulling out a real cable can
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#disconnects
bool MainWindow::confirmUnplug()
{
    if (!link->linkCable().exchangedRecently()) return true;
    return QMessageBox::warning(this, tr("bitrex"),
        tr("The games exchanged data a moment ago. Interrupting a trade can damage both players' saves.\n\nContinue?"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (confirmUnplug() && saveBatteryOrAsk()) QMainWindow::closeEvent(event);
    else event->ignore();
}
