#pragma once

#include "Core/Audio/APU.hpp"
#include "Core/Emulator.hpp"
#include "Core/Video/PPU.hpp"
#include "Frontend/Debugger/DebuggerWindow.hpp"
#include "Frontend/Settings.hpp"
#include "Frontend/SettingsDialog.hpp"
#include "Frontend/TcpLinkCable.hpp"
#include <QAudio>
#include <QByteArray>
#include <QElapsedTimer>
#include <QMainWindow>
#include <QString>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class ScreenWidget;
class SerialWindow;
class QAudioSink;
class QIODevice;
class QMediaDevices;
class QAction;
class QAudioDevice;
class QCloseEvent;
class QKeyEvent;
class QMenu;
class QTimer;

namespace mainwindow
{
    static constexpr size_t MINIMUM_ROM_SIZE      = 0x150;
    static constexpr uint8_t AUDIO_CHANNELS       = 2;
    static constexpr int MAX_QUEUED_AUDIO_BYTES   = apu::AUDIO_SAMPLE_RATE / 10 * AUDIO_CHANNELS * sizeof(int16_t);
    // A wait for the other player this long is mentioned on the screen
    static constexpr int LINK_WAIT_MILLISECONDS   = 1000;
    // How often the cartridge RAM is checked for changes to save
    static constexpr int BATTERY_CHECK_MILLISECONDS = 1000;
    // A game that never stops writing to its RAM is saved after this many checks
    static constexpr int MAX_UNSAVED_CHECKS       = 10;
    // A DMG/CGB frame is 70224 T-cycles at a 4194304 Hz clock: about 59.73 Hz.
}

// The application window: menus, ROM loading, frame timing and audio output.
class MainWindow final : public QMainWindow, private VBlankListener, private SettingsApplier,
                         private DebuggerWindowListener, private LinkListener
{
    private:
        ScreenWidget *screen;
        SerialWindow *serialWindow;
        DebuggerWindow *debuggerWindow;
        QAction *fullScreenAction;
        QAction *pauseAction;
        QAction *saveStateAction;
        QAction *loadStateAction;
        QAction *saveStateAsAction;
        QAction *loadStateFromAction;
        QTimer *timer;
        std::unique_ptr<QAudioSink> audioSink;
        QMediaDevices *mediaDevices = nullptr;
        QByteArray audioDeviceId;
        QIODevice *audioOutput = nullptr;
        bool audioStarted = false;
        std::unique_ptr<Emulator> emulator;
        std::string currentROMPath;
        // The cartridge RAM as last saved, and as of the last autosave check
        QTimer *batteryTimer;
        std::vector<uint8_t> savedRAM;
        std::vector<uint8_t> checkedRAM;
        int unsavedChecks = 0;
        bool autosaveFailed = false;
        Settings settings;
        bool offerRestartOnApply = true;
        QElapsedTimer frameClock;
        qint64 nextFrameDeadline = 0;
        std::vector<int16_t> pendingAudio;

        // The link cable. It stays connected while games come and go.
        std::unique_ptr<TcpLinkCable> link;
        QAction *linkStatusAction;
        QAction *hostAction;
        QAction *joinAction;
        QAction *unplugAction;
        bool pausedByPartner = false;
        bool runningFrame = false;
        QElapsedTimer linkWait;
        bool linkWaitShown = false;

        static std::string getSaveFilename(const std::string &filename);
        // Replaces the file only once all of it is written, so a failed write
        // leaves the old one as it was. Returns whether it worked.
        static bool writeFile(const QString &filename, const std::vector<uint8_t> &data);
        // Writes the game's battery save. Returns false if there are changes
        // that couldn't be written.
        bool saveBattery();
        // Saves before the game closes. If that fails, asks whether to go on
        // without saving, and returns the answer.
        bool saveBatteryOrAsk();
        // Saves the battery while the game runs, once the game has finished
        // writing to its RAM
        void autosaveBattery();
        // Empty if there is no save yet. Throws std::runtime_error if there
        // is one that can't be read, so that it isn't replaced by a new one.
        static std::vector<uint8_t> loadBatterySave(const std::string &filename);

        // Save states: the game's own (the ROM's name with .savestate), or
        // any file chosen in a dialog
        static QString getSaveStateFilename(const std::string &romPath);
        void setUpSaveStates(QMenu *menu);
        void updateSaveStateActions();
        // Whether the game can be saved or loaded now. Says why not on the screen.
        bool canUseSaveStates();
        void saveStateTo(const QString &filename);
        void loadStateFrom(const QString &filename);
        void saveStateAsDialog();
        void loadStateFromDialog();

        QAudioDevice chosenAudioDevice() const;
        void applyVolume();
        void setUpAudioOutput();
        // A problem the user can fix, like a missing file. bitrex stays open.
        void showError(const QString &message);
        // A problem the emulator can't continue from: saves the game, shows
        // the error and closes bitrex once it is dismissed
        void fatalError(const QString &message);
        // The game's title, console and cartridge, shown when it starts
        static QString describeGame(const CartridgeInfo &cartridgeInfo, Console console);
        void updateWindowTitle();
        void closeROM();
        bool openROM(const QString &filename);
        void openROMDialog();
        void runFrame();
        // VBlankListener: shows each finished frame
        void frameFinished(const FrameBuffer &frame) override;
        void audioStateChanged(QAudio::State state);
        // The audio outputs changed: follows the chosen one, or the default
        void audioDevicesChanged();
        void openEmulationSettings();
        void resizeToSettingsScale();
        void showSerialWindow();
        void showDebuggerWindow();
        // Help > About bitrex: the version, license and credits
        void showAbout();
        // File > Close ROM, after asking if the link cable is in use
        void askToCloseROM();
        void pauseToggled(bool paused);
        // Link > Disconnect, after asking
        void askToUnplug();
        // Like switching the console off and on: the save is kept and the
        // BIOS runs again. Returns whether it did.
        bool resetGame();
        // DebuggerWindowListener: a command lets the game go on, even if
        // it was paused
        void debuggerResumed() override;
        bool resetFromDebugger() override;
        // Emulation > Save State and Load State, with the game's own file
        void saveGameState();
        void loadGameState();
        // Shows, plays and times a frame that was run to its end
        void finishFrame(bool fastForwarding);

        void setUpLink(QMenu *menu);
        void hostLink();
        void joinLink();
        // LinkListener
        void linkStateChanged(const QString &message) override;
        void partnerChanged() override;
        void partnerPaused(bool paused) override;
        // Lets a game waiting on the other player go on
        void linkDataReceived() override;
        void updateLinkMenu();
        // A message over the picture, even with no game open
        void showLinkMessage(const QString &message);
        // Asks before something that would cut off an exchange between the games
        bool confirmUnplug();

        // Opens the Settings window on the given page
        void openSettings(SettingsDialog::Page page);
        // Saves new settings; returns whether that worked
        bool applySettings(const Settings &newSettings) override;
        void offerRestart();

        // Sizes the window so the picture is scale times the Game Boy's screen
        void resizeToScale(int scale);
        void setFullScreen(bool fullScreen);

    protected:
        void keyPressEvent(QKeyEvent *event) override;
        void closeEvent(QCloseEvent *event) override;

    public:
        explicit MainWindow(QWidget *parent = nullptr);
        ~MainWindow() override;

        // Called by std::terminate for an exception nothing caught: shows
        // the error, then ends the program
        [[noreturn]] static void reportUncaughtException();
};
