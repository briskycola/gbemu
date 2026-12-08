#include "Frontend/Settings.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QKeySequence>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>

namespace settings
{
    static constexpr const char *FILE_NAME = "settings.json";

    // JSON keys
    static constexpr const char *BOOT_ROMS               = "bootROMs";
    static constexpr const char *GAME_BOY_BOOT_ROM       = "gameBoy";
    static constexpr const char *GAME_BOY_COLOR_BOOT_ROM = "gameBoyColor";
    static constexpr const char *SUPER_GAME_BOY_BOOT_ROM = "superGameBoy";
    static constexpr const char *EMULATION               = "emulation";
    static constexpr const char *HARDWARE_MODEL          = "hardwareModel";
    static constexpr const char *FAST_FORWARD_SPEED      = "fastForwardSpeed";
    static constexpr const char *PAUSE_IN_BACKGROUND     = "pauseInBackground";
    static constexpr const char *VIDEO                   = "video";
    static constexpr const char *WINDOW_SCALE            = "windowScale";
    static constexpr const char *SCALING                 = "scaling";
    static constexpr const char *GAME_BOY_COLORS         = "gameBoyColors";
    static constexpr const char *SHOW_SGB_BORDER         = "showSuperGameBoyBorder";
    static constexpr const char *AUDIO                   = "audio";
    static constexpr const char *AUDIO_DEVICE            = "device";
    static constexpr const char *AUDIO_DEVICE_NAME       = "deviceName";
    static constexpr const char *VOLUME                  = "volume";
    static constexpr const char *MUTED                   = "muted";
    static constexpr const char *INPUT                   = "input";
    static constexpr const char *FAST_FORWARD_KEY        = "fastForward";
    static constexpr const char *ASSISTANT               = "assistant";
    static constexpr const char *ASSISTANT_BASE_URL      = "baseURL";
    static constexpr const char *ASSISTANT_MODEL         = "model";
    static constexpr const char *ASSISTANT_API_KEY       = "apiKey";

    // The words stored for each choice, in the order of its enum
    static const std::vector<QString> HARDWARE_MODEL_NAMES  = {"automatic", "gameBoy", "gameBoyColor", "superGameBoy"};
    static const std::vector<QString> SCALING_NAMES         = {"fit", "integer", "stretch"};
    static const std::vector<QString> GAME_BOY_COLORS_NAMES = {"gray", "green", "pocket"};
    static const std::array<QString, input::BUTTON_COUNT> BUTTON_NAMES =
        {"up", "down", "left", "right", "a", "b", "select", "start"};
}

const QString& Settings::bootROM(Console console) const
{
    switch (console)
    {
        case Console::GameBoyColor: return gameBoyColorBootROM;
        case Console::SuperGameBoy: return superGameBoyBootROM;
        default: return gameBoyBootROM;
    }
}

QString Settings::consoleName(Console console)
{
    switch (console)
    {
        case Console::GameBoyColor: return QCoreApplication::translate("Settings", "Game Boy Color");
        case Console::SuperGameBoy: return QCoreApplication::translate("Settings", "Super Game Boy");
        default: return QCoreApplication::translate("Settings", "Game Boy");
    }
}

QString Settings::filePath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))
        .filePath(settings::FILE_NAME);
}

Settings Settings::load()
{
    QFile file(filePath());
    if (!file.open(QIODevice::ReadOnly)) return Settings();
    return fromJson(QJsonDocument::fromJson(file.readAll()).object());
}

bool Settings::save() const
{
    // QSaveFile writes to a temporary file and swaps it in, so a failed
    // write never leaves a half-written settings file behind
    const QString path = filePath();
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) return false;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    file.write(QJsonDocument(toJson()).toJson(QJsonDocument::Indented));
    return file.commit();
}

QJsonObject Settings::toJson() const
{
    QJsonObject bootROMs;
    bootROMs[settings::GAME_BOY_BOOT_ROM] = gameBoyBootROM;
    bootROMs[settings::GAME_BOY_COLOR_BOOT_ROM] = gameBoyColorBootROM;
    bootROMs[settings::SUPER_GAME_BOY_BOOT_ROM] = superGameBoyBootROM;

    QJsonObject emulation;
    emulation[settings::HARDWARE_MODEL] = settings::HARDWARE_MODEL_NAMES[static_cast<int>(hardwareModel)];
    emulation[settings::FAST_FORWARD_SPEED] = fastForwardSpeed;
    emulation[settings::PAUSE_IN_BACKGROUND] = pauseInBackground;

    QJsonObject video;
    video[settings::WINDOW_SCALE] = windowScale;
    video[settings::SCALING] = settings::SCALING_NAMES[static_cast<int>(scaling)];
    video[settings::GAME_BOY_COLORS] = settings::GAME_BOY_COLORS_NAMES[static_cast<int>(gameBoyColors)];
    video[settings::SHOW_SGB_BORDER] = showSuperGameBoyBorder;

    QJsonObject root;
    root[settings::BOOT_ROMS] = bootROMs;
    root[settings::EMULATION] = emulation;
    root[settings::VIDEO] = video;

    QJsonObject audio;
    audio[settings::AUDIO_DEVICE] = audioDevice;
    audio[settings::AUDIO_DEVICE_NAME] = audioDeviceName;
    audio[settings::VOLUME] = volume;
    audio[settings::MUTED] = muted;
    root[settings::AUDIO] = audio;

    // Keys are stored by name, such as "W" or "Return"
    QJsonObject input;
    for (size_t button = 0; button < input::BUTTON_COUNT; button++)
        input[settings::BUTTON_NAMES[button]] = QKeySequence(buttonKeys[button]).toString(QKeySequence::PortableText);
    input[settings::FAST_FORWARD_KEY] = QKeySequence(fastForwardKey).toString(QKeySequence::PortableText);
    root[settings::INPUT] = input;

    QJsonObject assistantObject;
    assistantObject[settings::ASSISTANT_BASE_URL] = assistant.baseURL;
    assistantObject[settings::ASSISTANT_MODEL] = assistant.model;
    assistantObject[settings::ASSISTANT_API_KEY] = assistant.apiKey;
    root[settings::ASSISTANT] = assistantObject;
    return root;
}

int Settings::nameIndex(const QString &name, const std::vector<QString> &names, int fallback)
{
    const std::vector<QString>::const_iterator nameEntry = std::find(names.begin(), names.end(), name);
    return nameEntry == names.end() ? fallback : static_cast<int>(nameEntry - names.begin());
}

Settings Settings::fromJson(const QJsonObject &root)
{
    Settings loadedSettings;
    const QJsonObject bootROMs = root.value(settings::BOOT_ROMS).toObject();
    loadedSettings.gameBoyBootROM = bootROMs.value(settings::GAME_BOY_BOOT_ROM).toString();
    loadedSettings.gameBoyColorBootROM = bootROMs.value(settings::GAME_BOY_COLOR_BOOT_ROM).toString();
    loadedSettings.superGameBoyBootROM = bootROMs.value(settings::SUPER_GAME_BOY_BOOT_ROM).toString();

    // Older settings files kept the hardware model at the top level
    const QJsonObject emulation = root.value(settings::EMULATION).toObject();
    const QString model = emulation.contains(settings::HARDWARE_MODEL)
        ? emulation.value(settings::HARDWARE_MODEL).toString()
        : root.value(settings::HARDWARE_MODEL).toString();
    loadedSettings.hardwareModel = static_cast<HardwareModel>(nameIndex(
        model, settings::HARDWARE_MODEL_NAMES, static_cast<int>(loadedSettings.hardwareModel)));
    const int speed = emulation.value(settings::FAST_FORWARD_SPEED).toInt(loadedSettings.fastForwardSpeed);
    if (std::find(emulation::FAST_FORWARD_SPEEDS.begin(), emulation::FAST_FORWARD_SPEEDS.end(), speed)
        != emulation::FAST_FORWARD_SPEEDS.end())
    {
        loadedSettings.fastForwardSpeed = speed;
    }
    loadedSettings.pauseInBackground = emulation.value(settings::PAUSE_IN_BACKGROUND).toBool(loadedSettings.pauseInBackground);

    const QJsonObject video = root.value(settings::VIDEO).toObject();
    loadedSettings.windowScale = std::clamp(video.value(settings::WINDOW_SCALE).toInt(loadedSettings.windowScale),
                                    video::MIN_WINDOW_SCALE, video::MAX_WINDOW_SCALE);
    loadedSettings.scaling = static_cast<ScreenScaling>(nameIndex(
        video.value(settings::SCALING).toString(), settings::SCALING_NAMES, static_cast<int>(loadedSettings.scaling)));
    loadedSettings.gameBoyColors = static_cast<GameBoyColors>(nameIndex(
        video.value(settings::GAME_BOY_COLORS).toString(), settings::GAME_BOY_COLORS_NAMES,
        static_cast<int>(loadedSettings.gameBoyColors)));
    loadedSettings.showSuperGameBoyBorder = video.value(settings::SHOW_SGB_BORDER).toBool(loadedSettings.showSuperGameBoyBorder);

    const QJsonObject audio = root.value(settings::AUDIO).toObject();
    loadedSettings.audioDevice = audio.value(settings::AUDIO_DEVICE).toString();
    loadedSettings.audioDeviceName = audio.value(settings::AUDIO_DEVICE_NAME).toString();
    loadedSettings.volume = std::clamp(audio.value(settings::VOLUME).toInt(loadedSettings.volume), 0, audio::MAX_VOLUME);
    loadedSettings.muted = audio.value(settings::MUTED).toBool(loadedSettings.muted);

    const QJsonObject input = root.value(settings::INPUT).toObject();
    for (size_t button = 0; button < input::BUTTON_COUNT; button++)
    {
        const QKeySequence keys = QKeySequence::fromString(
            input.value(settings::BUTTON_NAMES[button]).toString(), QKeySequence::PortableText);
        if (!keys.isEmpty()) loadedSettings.buttonKeys[button] = keys[0].key();
    }
    const QKeySequence fastForward = QKeySequence::fromString(
        input.value(settings::FAST_FORWARD_KEY).toString(), QKeySequence::PortableText);
    if (!fastForward.isEmpty()) loadedSettings.fastForwardKey = fastForward[0].key();

    const QJsonObject assistant = root.value(settings::ASSISTANT).toObject();
    loadedSettings.assistant.baseURL = assistant.value(settings::ASSISTANT_BASE_URL).toString(loadedSettings.assistant.baseURL);
    loadedSettings.assistant.model = assistant.value(settings::ASSISTANT_MODEL).toString();
    loadedSettings.assistant.apiKey = assistant.value(settings::ASSISTANT_API_KEY).toString();
    return loadedSettings;
}

bool Settings::needsRestart(const Settings &otherSettings) const
{
    return gameBoyBootROM != otherSettings.gameBoyBootROM
        || gameBoyColorBootROM != otherSettings.gameBoyColorBootROM
        || superGameBoyBootROM != otherSettings.superGameBoyBootROM
        || hardwareModel != otherSettings.hardwareModel;
}

// Comparing the JSON compares every setting, so none can be forgotten
bool Settings::operator==(const Settings &otherSettings) const
{
    return toJson() == otherSettings.toJson();
}
