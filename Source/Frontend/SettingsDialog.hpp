#pragma once

#include "Frontend/Settings.hpp"
#include <QDialog>
#include <array>

class KeyBindingButton;
class QCheckBox;
class QComboBox;
class QGridLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QSlider;
class QStackedWidget;

// The Settings window: a list of categories on the left, the selected
// category's page on the right, and OK / Cancel / Apply at the bottom.
// Applies the settings the dialog was given, for OK and Apply
class SettingsApplier
{
    public:
        virtual ~SettingsApplier() = default;
        // Returns whether they could be applied (saved)
        virtual bool applySettings(const Settings &newSettings) = 0;
};

class SettingsDialog final : public QDialog
{
    public:
        enum class Page
        {
            Emulation,
            BIOS,
            Video,
            Audio,
            Input,
            Assistant,
        };

        // OK and Apply give the edited settings to applier
        SettingsDialog(const Settings &settings, SettingsApplier &applier, QWidget *parent = nullptr);

        void showPage(Page page);

    private:
        SettingsApplier &applier;
        QListWidget *categories;
        QStackedWidget *pages;
        QLineEdit *gameBoyBootROMEdit;
        QLineEdit *gameBoyColorBootROMEdit;
        QLineEdit *superGameBoyBootROMEdit;
        QComboBox *hardwareModelBox;
        QComboBox *fastForwardSpeedBox;
        QCheckBox *pauseInBackgroundBox;
        QComboBox *windowScaleBox;
        QComboBox *scalingBox;
        QComboBox *gameBoyColorsBox;
        QCheckBox *superGameBoyBorderBox;
        QComboBox *audioDeviceBox;
        QSlider *volumeSlider;
        QLabel *volumeLabel;
        QCheckBox *mutedBox;
        std::array<KeyBindingButton *, input::BUTTON_COUNT> buttonKeyButtons{};
        KeyBindingButton *fastForwardKeyButton;
        QLineEdit *assistantBaseURLEdit;
        QLineEdit *assistantModelEdit;
        QLineEdit *assistantAPIKeyEdit;

        QWidget* createBIOSPage(const Settings &settings);
        // Adds a boot ROM's row to the BIOS page: label, path, Browse button.
        // Returns the path's edit box.
        QLineEdit *addBootROMRow(QGridLayout *grid, int row, const QString &label, const QString &path,
                                 void (SettingsDialog::*browse)());
        QWidget* createEmulationPage(const Settings &settings);
        QWidget* createVideoPage(const Settings &settings);
        QWidget* createAudioPage(const Settings &settings);
        QWidget* createInputPage(const Settings &settings);
        QWidget* createAssistantPage(const Settings &settings);

        // The Game Boy buttons' names, in the order of GBButton
        static std::array<QString, input::BUTTON_COUNT> buttonNames();

        // Explains which buttons (or the fast-forward key) share a key, if
        // any. Returns whether each has a key of its own.
        bool checkButtonKeys(const Settings &dialogSettings);

        // An empty path is fine (bitrex asks for it when a game needs it), but
        // a chosen file has to exist and be a BIOS of the right size.
        // Explains what is wrong, if anything. Returns whether it is usable.
        bool checkBootROM(const QString &path, const QString &name, size_t expectedSize);

        // The volume as the Audio page shows it
        static QString volumeText(int volume);

        // Lists "System default" and every connected output, selecting the
        // device with the given ID. A chosen device that is unplugged stays
        // listed under its saved name, so applying doesn't forget it.
        void listAudioDevices(const QString &selectedID, const QString &selectedName);
        void browseForBootROM(QLineEdit *pathEdit, Console console);

        // The settings as currently shown in the window
        Settings editedSettings() const;

        // Checks the chosen boot ROMs and applies the settings.
        // Returns false, after explaining why, if they are not valid.
        bool applyChanges();
        // OK: applies the settings, and closes if that worked
        void applyAndClose();
        // The Browse buttons on the BIOS page
        void browseForGameBoyBootROM();
        void browseForGameBoyColorBootROM();
        void browseForSuperGameBoyBootROM();
        void showVolume(int volume);
        // The audio outputs changed: lists them again, keeping the choice
        void audioDevicesChanged();
        void restoreDefaultKeys();
};
