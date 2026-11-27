#include "Frontend/MainWindow.hpp"
#include "Core/Emulator.hpp"
#include "Core/Common/File.hpp"
#include "Core/Video/FrameBuffer.hpp"
#include "Frontend/ScreenWidget.hpp"
#include "Frontend/SerialWindow.hpp"
#include <QAction>
#include <QApplication>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QDebug>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QIODevice>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMediaDevices>
#include <QMenuBar>
#include <QMessageBox>
#include <QTimer>
#include <algorithm>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iterator>
#include <utility>

std::string MainWindow::getSaveFilename(const std::string &filename) { return filename + ".battery"; }

bool MainWindow::fileExists(const std::string &filename)
{
    std::ifstream file(filename.c_str(), std::ios::binary);
    return file.good();
}

void MainWindow::saveBatteryState(Emulator *emulator, const std::string &filename)
{
    if (!emulator) return;
    // Only cartridges with a battery keep anything when switched off
    const std::vector<uint8_t> saveData = emulator->getSaveData();
    if (saveData.empty()) return;
    // Save files are raw bytes, so always open them in binary mode.
    std::ofstream outputFile(getSaveFilename(filename), std::ios::binary);
    std::copy(saveData.begin(), saveData.end(), std::ostreambuf_iterator<char>(outputFile));
}

std::vector<uint8_t> MainWindow::loadBatterySave(const std::string &filename)
{
    const std::string saveFile = getSaveFilename(filename);
    return fileExists(saveFile) ? readFile(saveFile) : std::vector<uint8_t>{};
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
        this, tr("gbemu"), tr("Restart the current game to use the new settings?"));
    if (answer == QMessageBox::Yes) openROM(QString::fromStdString(currentROMPath));
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), settings(Settings::load())
{
    setWindowTitle("gbemu");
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
    connect(closeAction, &QAction::triggered, this, &MainWindow::closeROM);
    fileMenu->addSeparator();
    QAction *exitAction = fileMenu->addAction(tr("E&xit"));
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, qApp, &QApplication::quit);

    QMenu *emulationMenu = menuBar()->addMenu(tr("&Emulation"));
    pauseAction = emulationMenu->addAction(tr("&Pause"));
    pauseAction->setCheckable(true);
    pauseAction->setShortcut(Qt::CTRL | Qt::Key_P);
    connect(pauseAction, &QAction::toggled, this, &MainWindow::updateWindowTitle);
    QAction *resetAction = emulationMenu->addAction(tr("&Reset"));
    resetAction->setShortcut(Qt::CTRL | Qt::Key_R);
    connect(resetAction, &QAction::triggered, this, &MainWindow::resetGame);

    QMenu *viewMenu = menuBar()->addMenu(tr("&View"));
    fullScreenAction = viewMenu->addAction(tr("&Full Screen"));
    fullScreenAction->setCheckable(true);
    fullScreenAction->setShortcut(QKeySequence::FullScreen);
    connect(fullScreenAction, &QAction::triggered, this, &MainWindow::setFullScreen);
    serialWindow = new SerialWindow(this);
    QAction *serialAction = viewMenu->addAction(tr("&Serial"));
    connect(serialAction, &QAction::triggered, this, &MainWindow::showSerialWindow);

    // The menu bar is hidden in full screen, so the window holds the shortcuts too
    addAction(fullScreenAction);
    addAction(pauseAction);
    addAction(resetAction);

    QMenu *settingsMenu = menuBar()->addMenu(tr("&Settings"));
    QAction *settingsAction = settingsMenu->addAction(tr("&Settings..."));
    settingsAction->setShortcut(QKeySequence::Preferences);
    connect(settingsAction, &QAction::triggered, this, &MainWindow::openEmulationSettings);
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

bool MainWindow::resetGame()
{
    if (!emulator) return false;
    return openROM(QString::fromStdString(currentROMPath));
}

MainWindow::~MainWindow()
{
    timer->stop();
    closeROM();
    if (audioSink) audioSink->stop();
}

void MainWindow::loadInitialROM(const QString &filename) { if (!filename.isEmpty()) openROM(filename); }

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
    QMessageBox::critical(this, tr("gbemu"), message);
}

// The emulator hit a state it can't continue from. The game's save is
// written first, since its RAM is still intact, then the error is shown and
// gbemu closes when it is dismissed.
void MainWindow::fatalError(const QString &message)
{
    timer->stop();
    if (audioSink) audioSink->stop();

    QString text = tr("gbemu ran into an error it can't recover from and has to close.\n\n%1").arg(message);
    if (emulator)
    {
        if (!emulator->getSaveData().empty()) text += tr("\n\nThe game's save was written before closing.");
        saveBatteryState(emulator.get(), currentROMPath);
        // Closing the window must not run or save it again
        screen->setEmulator(nullptr);
        emulator.reset();
    }

    QMessageBox::critical(this, tr("gbemu"), text);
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
    QMessageBox::critical(nullptr, tr("gbemu"),
        tr("gbemu ran into an error it can't recover from and has to close.\n\n%1").arg(message));
    std::abort();
}

void MainWindow::closeROM()
{
    if (!emulator) return;
    saveBatteryState(emulator.get(), currentROMPath);
    emulator.reset();
    currentROMPath.clear();
    if (audioSink) audioSink->stop();
    audioOutput = nullptr;
    audioStarted = false;
    pendingAudio.clear();
    screen->setEmulator(nullptr);
    screen->clear();
    updateWindowTitle();
}

// "gbemu - game.gb", with "(Paused)" while paused
void MainWindow::updateWindowTitle()
{
    QString title = currentROMPath.empty()
        ? tr("gbemu") : tr("gbemu - %1").arg(QFileInfo(QString::fromStdString(currentROMPath)).fileName());
    if (pauseAction->isChecked()) title += tr(" (Paused)");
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
    if (emulator) saveBatteryState(emulator.get(), currentROMPath);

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
                this, tr("gbemu"),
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
    screen->setEmulator(emulator.get());
    // Only an original Game Boy shows plain shades, which can be recolored
    screen->setRecolorShades(console == Console::GameBoy);
    screen->clear();
    serialWindow->clear();
    screen->showMessage(describeGame(emulator->getCartridgeInfo(), console));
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
    if (!filename.isEmpty()) openROM(filename);
}

void MainWindow::runFrame()
{
    if (!emulator || pauseAction->isChecked()) return;
    if (settings.pauseInBackground && !isActiveWindow()) return;

    const qint64 now = frameClock.nsecsElapsed();
    if (now < nextFrameDeadline) return;
    if (nextFrameDeadline == 0) nextFrameDeadline = now;

    // Fast-forward runs frames more often, and is silent: its sound would
    // come out sped up and chopped
    const bool fastForwarding = screen->isFastForwarding();
    const int speed = fastForwarding ? settings.fastForwardSpeed : 1;

    try
    {
        emulator->runFrame(*this);
        serialWindow->append(emulator->takeSerialOutput());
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
    catch (const std::exception &error)
    {
        fatalError(QString::fromStdString(error.what()));
    }
}
