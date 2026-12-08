#pragma once

#include "Frontend/Assistant/AssistantTools.hpp"
#include "Frontend/Assistant/ChatClient.hpp"
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

namespace assistant_session
{
    // How many times the model may call tools for one message before it has
    // to answer
    static constexpr int MAX_ROUNDS = 30;
    // The conversation is cut back, oldest exchanges first, past this many messages
    static constexpr int MAX_HISTORY_MESSAGES = 200;
    // The most of a RAM map the model is given, so a huge file can't crowd
    // out the conversation (about 8,000 tokens)
    static constexpr int MAX_RAM_MAP_CHARACTERS = 32000;
}

// One conversation with the assistant. The user sends a message; the model
// answers, perhaps after calling tools, which run here one at a time; risky
// ones ask the user first.
//
// The conversation is kept in memory only. It is never written to disk, and
// clear() or closing bitrex forgets it.
class AssistantSession
{
    public:
        using Confirm = std::function<void(const QString &action, std::function<void(bool)> answer)>;

        explicit AssistantSession(GameControl &control);

        void setSettings(const ChatSettings &newSettings) { settings = newSettings; }
        const ChatSettings &getSettings() const { return settings; }
        // Whether a model and base URL are set
        bool isConfigured() const;

        void send(const QString &text);
        // Stops waiting for the model and the running tool. The conversation
        // stays usable.
        void stop();
        // Forgets the conversation
        void clear();
        bool isBusy() const { return busy; }

        // Whether the link cable is in use. The assistant is off meanwhile:
        // a tool pausing or resetting this game would hold up the other
        // player's too. Linking stops whatever it was doing.
        void setLinked(bool newLinked);
        bool isLinked() const { return linked; }
        // Why it is off while linked
        static QString linkedMessage();

        AssistantTools &getTools() { return tools; }

        // The open game's RAM map, for the model to go by: what each address
        // holds and how. The user loads one per game, and bitrex keeps a copy
        // in its configuration folder, found by the game's header (title and
        // checksum), so renaming or moving the ROM doesn't lose it.
        bool hasGame() const;
        // Reads the open game's RAM map, if it has one. Call when the game
        // changes.
        void loadRAMMap();
        // Keeps a copy of a text file as the open game's RAM map. Returns
        // false, and says why in error, if it can't.
        bool importRAMMap(const QString &path, QString &error);
        void removeRAMMap();
        bool hasRAMMap() const { return !ramMap.isEmpty(); }
        // The map's text, without reading a file
        void setRAMMap(const QString &text);
        const QString &getRAMMap() const { return ramMap; }

        // What the session tells the window
        void setOnReply(std::function<void(const QString &)> callback) { onReply = std::move(callback); }
        void setOnAction(std::function<void(const QString &, bool error, const QString &result)> callback)
        {
            onAction = std::move(callback);
        }
        void setOnError(std::function<void(const QString &)> callback) { onError = std::move(callback); }
        void setOnBusyChanged(std::function<void(bool)> callback) { onBusyChanged = std::move(callback); }
        void setConfirm(Confirm callback) { confirm = std::move(callback); }

        // The instructions sent ahead of the conversation, with the game's
        // RAM map
        QString systemPrompt() const;

    private:
        AssistantTools tools;
        ChatClient client;
        GameControl &control;
        QString ramMap;
        ChatSettings settings;
        QJsonArray history;
        bool busy = false;
        bool linked = false;
        int rounds = 0;
        // The tool calls of the last reply, and which runs next
        std::vector<ToolCall> pendingCalls;
        size_t nextCall = 0;
        // Bumped by stop() and clear(), so answers to what they cut off are ignored
        int generation = 0;

        std::function<void(const QString &)> onReply;
        std::function<void(const QString &, bool, const QString &)> onAction;
        std::function<void(const QString &)> onError;
        std::function<void(bool)> onBusyChanged;
        Confirm confirm;

        // A message in the conversation
        static QJsonObject message(const QString &role, const QString &content);

        // Where the open game's RAM map is kept, or "" with no game
        QString ramMapPath() const;

        void setBusy(bool newBusy);
        // Without allowTools, the model may not call any more tools
        void request(bool allowTools);
        void replied(const ChatReply &reply);
        void runNextCall();
        void finishCall(const ToolCall &call, const ToolResult &result);
        // Answers the calls that won't run, so the conversation stays valid
        void skipRemainingCalls(const QString &why);
        void trimHistory();
};
