#pragma once

#include "APU.hpp"
#include "Common.hpp"
#include "Emulator.hpp"
#include "PPU.hpp"
#include "Settings.hpp"
#include "SettingsDialog.hpp"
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
class QAudioSink;
class QIODevice;
class QMediaDevices;
class QTimer;

namespace mainwindow
{
    static constexpr size_t MINIMUM_ROM_SIZE      = 0x150;
    static constexpr uint8_t AUDIO_CHANNELS       = 2;
    static constexpr int MAX_QUEUED_AUDIO_BYTES   = apu::AUDIO_SAMPLE_RATE / 10 * AUDIO_CHANNELS * sizeof(int16_t);
    // A DMG/CGB frame is 70224 T-cycles at a 4194304 Hz clock: about 59.73 Hz.
    static constexpr qint64 FRAME_PERIOD_NS       = (1'000'000'000LL * ppu::CLOCKS_PER_FRAME) / common::GAMEBOY_CLOCK_RATE;
}

// The application window: menus, ROM loading, frame timing and audio output.
class MainWindow final : public QMainWindow, private VBlankListener, private SettingsApplier
{
    private:
        ScreenWidget *screen;
        QTimer *timer;
        std::unique_ptr<QAudioSink> audioSink;
        QMediaDevices *mediaDevices = nullptr;
        QByteArray audioDeviceId;
        QIODevice *audioOutput = nullptr;
        bool audioStarted = false;
        std::unique_ptr<Emulator> emulator;
        std::string currentROMPath;
        Settings settings;
        bool offerRestartOnApply = true;
        QElapsedTimer frameClock;
        qint64 nextFrameDeadline = 0;
        std::vector<int16_t> pendingAudio;

        static std::string getSaveFilename(const std::string &filename);
        static bool fileExists(const std::string &filename);
        static void saveBatteryState(Emulator *emulator, const std::string &filename);
        static std::vector<uint8_t> loadBatterySave(const std::string &filename);

        void setUpAudioOutput();
        void showError(const QString &message);
        void closeROM();
        bool openROM(const QString &filename);
        void openROMDialog();
        void runFrame();
        // VBlankListener: shows each finished frame
        void frameFinished(const FrameBuffer &frame) override;
        void audioStateChanged(QAudio::State state);
        // The audio outputs changed: follows the new default
        void audioDevicesChanged();
        void openBIOSSettings();

        // Opens the Settings window on the given page
        void openSettings(SettingsDialog::Page page);
        // Saves new settings; returns whether that worked
        bool applySettings(const Settings &newSettings) override;
        void offerRestart();

    public:
        explicit MainWindow(QWidget *parent = nullptr);
        ~MainWindow() override;

        void loadInitialROM(const QString &filename);
};
