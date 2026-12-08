#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QPointer>
#include <QString>
#include <QUrl>
#include <functional>
#include <vector>

class QNetworkReply;

namespace chat_client
{
    // A reply that takes longer than this, with nothing arriving, is given up on
    static constexpr int TRANSFER_TIMEOUT_MILLISECONDS = 120000;
    // The environment variable read when no API key is set
    static constexpr const char *API_KEY_VARIABLE = "OPENAI_API_KEY";
}

// Where the assistant's model is: any server with OpenAI's chat completions
// API, such as OpenAI, Anthropic (https://api.anthropic.com/v1), Ollama
// (http://localhost:11434/v1) or LM Studio (http://localhost:1234/v1)
class ChatSettings
{
    public:
        QString baseURL;
        QString model;
        // Empty uses the OPENAI_API_KEY environment variable, and a server
        // that needs no key gets none
        QString apiKey;

        QString effectiveAPIKey() const;
        bool operator==(const ChatSettings &other) const
        {
            return baseURL == other.baseURL && model == other.model && apiKey == other.apiKey;
        }
        bool operator!=(const ChatSettings &other) const { return !(*this == other); }
};

// A function the model asked to call
class ToolCall
{
    public:
        QString id;
        QString name;
        QJsonObject arguments;
        // Whether the arguments were a JSON object, as they should be
        bool argumentsValid = true;
};

// What came back for one request
class ChatReply
{
    public:
        bool ok = false;
        QString error;
        // The assistant's message, as it goes back into the conversation
        QJsonObject message;
        QString content;
        std::vector<ToolCall> toolCalls;
};

// Sends a conversation to {baseURL}/chat/completions and reads the reply.
// One request at a time.
// https://platform.openai.com/docs/api-reference/chat/create
class ChatClient
{
    public:
        using Done = std::function<void(const ChatReply &)>;

        ChatClient() = default;
        ~ChatClient();
        ChatClient(const ChatClient &) = delete;
        ChatClient &operator=(const ChatClient &) = delete;

        // done is called when the reply arrives or the request fails, but
        // not after abort(). Without allowTools the model is told not to call
        // any (the tools are still sent, since the conversation may hold
        // earlier calls).
        void send(const ChatSettings &settings, const QJsonArray &messages, const QJsonArray &tools, bool allowTools,
                  Done done);
        void abort();
        bool isBusy() const { return !reply.isNull(); }

        // The chat completions URL for a base URL, with or without a
        // trailing slash
        static QUrl endpoint(const QString &baseURL);
        // Reads a response: its HTTP status (0 when none arrived), body, and
        // the network error if there was one
        static ChatReply parse(int status, const QByteArray &body, const QString &networkError);

    private:
        QNetworkAccessManager manager;
        QPointer<QNetworkReply> reply;
};
