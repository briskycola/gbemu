#pragma once

#include "Core/IO/Input.hpp"
#include "Frontend/Assistant/GameControl.hpp"
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <array>
#include <cstddef>
#include <cstdint>

namespace assistant_tools
{
    static constexpr size_t BUTTON_COUNT = 8;
    // The most bytes read_memory and write_memory take at once
    static constexpr int MAX_MEMORY_BYTES = 256;
    static constexpr int MAX_DISASSEMBLY_LINES = 50;
    static constexpr int DEFAULT_DISASSEMBLY_LINES = 10;
    // About 10 seconds of the game
    static constexpr int MAX_FRAMES = 600;
    static constexpr int DEFAULT_PRESS_FRAMES = 6;
    // How long a step, pause or run_to may take before the tool gives up waiting
    static constexpr int PAUSE_WAIT_MILLISECONDS = 5000;
    // Extra time allowed on top of the frames themselves, for slow machines
    static constexpr int FRAME_WAIT_SLACK_MILLISECONDS = 5000;
    // A frame is about 16.7 ms
    static constexpr int MILLISECONDS_PER_FRAME = 17;
}

// What a tool did, as the model reads it
class ToolResult
{
    public:
        QString text;
        bool error = false;

        static ToolResult ok(const QString &text) { return ToolResult{text, false}; }
        static ToolResult failed(const QString &text) { return ToolResult{text, true}; }
};

// Is given each tool's result
class ToolListener
{
    public:
        virtual ~ToolListener() = default;
        virtual void toolFinished(const ToolResult &result) = 0;
};

// The tools the assistant can call: their definitions, in the OpenAI
// function-calling format, and what each does to the game through a
// GameControl.
//
// Most tools finish at once. Those that let the game run (press_buttons,
// wait_frames, pause, the steps and run_to) finish when enough frames are
// done or the debugger pauses, which the window reports through frameDone()
// and paused(). Only one tool runs at a time.
//
// Addresses are text: hex with or without $ or 0x ("$C0A0", "0xC0A0",
// "C0A0"), or a label from the symbol file.
class AssistantTools final : public QObject
{
    public:
        // The listener is given each tool's result
        AssistantTools(GameControl &control, ToolListener &listener);

        // Every tool, for the request's "tools"
        static QJsonArray definitions();
        // Tools that ask the user before they run: reset, and writing memory
        // or registers
        static bool isRisky(const QString &name);
        // What a call will do, for the chat log and the confirmation
        static QString describe(const QString &name, const QJsonObject &arguments);

        // Runs a tool. Its result goes to the listener once, maybe before
        // call() returns.
        void call(const QString &name, const QJsonObject &arguments);
        bool isWaiting() const { return waiting != Waiting::Nothing; }

        // From the window
        void frameDone();
        void paused();
        // The game was reset, opened or closed
        void gameChanged();
        // Gives up on the running tool without a result, and lets go of any
        // buttons it held
        void cancel();

    private:
        enum class Waiting
        {
            Nothing,
            Frames, // For framesLeft more frames, holding the buttons in held
            Pause,  // For the debugger to pause
        };

        GameControl &control;
        ToolListener &listener;
        Waiting waiting = Waiting::Nothing;
        int framesLeft = 0;
        std::array<bool, assistant_tools::BUTTON_COUNT> held{};
        // What the waiting tool was doing, for its result
        QString pendingWhat;
        QTimer timeout;

        // Pieces of the tools' definitions: a parameter, an address
        // parameter, and a whole tool with its parameters
        static QJsonObject property(const QString &type, const QString &description);
        static QJsonObject addressProperty(const QString &description);
        static QJsonObject function(const QString &name, const QString &description,
                                    const QJsonObject &properties = QJsonObject(),
                                    const QStringList &required = QStringList());
        // Reads "$C0A0", "0xC0A0" or "C0A0"
        static bool parseHex(QString text, uint32_t &value);
        // A whole number argument, or fallback when it is missing. Returns
        // false if it isn't a whole number.
        static bool integer(const QJsonObject &arguments, const QString &key, int fallback, int &value);
        // The Z, N, H and C flags in F
        static QString flags(uint8_t flagBits);
        // "a + start"
        static QString buttonList(const QJsonArray &buttons);

        void waitForFrames(int frames, const QString &description);
        void waitForPause(const QString &description);
        // The waiting tool is done
        void finish(const ToolResult &result);
        // Gives the listener a tool's result
        void report(const ToolResult &result);
        void releaseButtons();
        void timedOut();

        // The address in an argument, or why it isn't one
        bool address(const QJsonObject &arguments, const QString &key, uint16_t &value, QString &error) const;
        QString place(uint16_t address) const;
        QString registersText() const;

        ToolResult gameInfo() const;
        ToolResult readMemory(const QJsonObject &arguments) const;
        ToolResult writeMemory(const QJsonObject &arguments);
        ToolResult setRegisters(const QJsonObject &arguments);
        ToolResult disassemble(const QJsonObject &arguments) const;
        ToolResult lookupSymbol(const QJsonObject &arguments) const;
        ToolResult listBreakpoints() const;
        ToolResult addBreakpoint(const QJsonObject &arguments);
        ToolResult removeBreakpoint(const QJsonObject &arguments);
        ToolResult addWatchpoint(const QJsonObject &arguments);
        ToolResult removeWatchpoint(const QJsonObject &arguments);
        ToolResult reset();
        void pause();
        void step(const QJsonObject &arguments);
        void runTo(const QJsonObject &arguments);
        void pressButtons(const QJsonObject &arguments);
        void waitFrames(const QJsonObject &arguments);
};
