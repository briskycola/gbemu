#include "Frontend/Assistant/ChatClient.hpp"
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QtGlobal>
#include <utility>

QString ChatSettings::effectiveAPIKey() const
{
    if (!apiKey.trimmed().isEmpty()) return apiKey.trimmed();
    return qEnvironmentVariable(chat_client::API_KEY_VARIABLE).trimmed();
}

ChatClient::ChatClient(ChatReplyListener &listener) : listener(listener)
{
}

ChatClient::~ChatClient()
{
    abort();
}

QUrl ChatClient::endpoint(const QString &baseURL)
{
    QString base = baseURL.trimmed();
    while (base.endsWith(QLatin1Char('/'))) base.chop(1);
    return QUrl(base + QStringLiteral("/chat/completions"));
}

void ChatClient::send(const ChatSettings &settings, const QJsonArray &messages, const QJsonArray &tools,
                      bool allowTools)
{
    abort();
    QNetworkRequest request(endpoint(settings.baseURL));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setTransferTimeout(chat_client::TRANSFER_TIMEOUT_MILLISECONDS);
    const QString key = settings.effectiveAPIKey();
    if (!key.isEmpty()) request.setRawHeader("Authorization", "Bearer " + key.toUtf8());

    QJsonObject body{{QStringLiteral("model"), settings.model}, {QStringLiteral("messages"), messages}};
    if (!tools.isEmpty())
    {
        body[QStringLiteral("tools")] = tools;
        body[QStringLiteral("tool_choice")] = allowTools ? QStringLiteral("auto") : QStringLiteral("none");
    }

    reply = manager.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, &ChatClient::replyFinished);
}

void ChatClient::replyFinished()
{
    QNetworkReply *finished = reply;
    reply.clear();
    finished->deleteLater();
    const int status = finished->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QString networkError = finished->error() == QNetworkReply::NoError ? QString() : finished->errorString();
    listener.chatReplied(parse(status, finished->readAll(), networkError));
}

void ChatClient::abort()
{
    if (reply.isNull()) return;
    QNetworkReply *running = reply;
    reply.clear();
    // Its finished signal, which abort() sends, is no longer wanted
    running->disconnect(this);
    running->abort();
    running->deleteLater();
}

ChatReply ChatClient::parse(int status, const QByteArray &body, const QString &networkError)
{
    ChatReply result;
    QJsonParseError jsonError;
    const QJsonDocument document = QJsonDocument::fromJson(body, &jsonError);
    const QJsonObject root = document.object();

    // Servers explain errors as {"error": {"message": ...}}, or sometimes
    // {"error": "..."}
    const QJsonValue error = root.value(QStringLiteral("error"));
    QString explanation = error.isObject() ? error.toObject().value(QStringLiteral("message")).toString() : error.toString();
    if (status >= 400 || (status == 0 && !networkError.isEmpty()) || !explanation.isEmpty())
    {
        if (explanation.isEmpty()) explanation = networkError.isEmpty() ? QString::fromUtf8(body.left(300)).trimmed() : networkError;
        result.error = status > 0 ? QStringLiteral("The server answered %1: %2").arg(status).arg(explanation)
                                  : QStringLiteral("Couldn't reach the server: %1").arg(explanation);
        return result;
    }
    if (jsonError.error != QJsonParseError::NoError || !document.isObject())
    {
        result.error = QStringLiteral("The server's reply isn't JSON: %1").arg(QString::fromUtf8(body.left(300)).trimmed());
        return result;
    }

    const QJsonArray choices = root.value(QStringLiteral("choices")).toArray();
    if (choices.isEmpty())
    {
        result.error = QStringLiteral("The server's reply has no choices.");
        return result;
    }
    const QJsonObject message = choices.first().toObject().value(QStringLiteral("message")).toObject();
    result.content = message.value(QStringLiteral("content")).toString();

    // What goes back into the conversation: only what the API takes there
    result.message[QStringLiteral("role")] = QStringLiteral("assistant");
    result.message[QStringLiteral("content")] = result.content.isEmpty() ? QJsonValue() : QJsonValue(result.content);
    const QJsonArray calls = message.value(QStringLiteral("tool_calls")).toArray();
    if (!calls.isEmpty()) result.message[QStringLiteral("tool_calls")] = calls;

    for (const QJsonValue &value : calls)
    {
        const QJsonObject call = value.toObject();
        const QJsonObject function = call.value(QStringLiteral("function")).toObject();
        ToolCall toolCall;
        toolCall.id = call.value(QStringLiteral("id")).toString();
        toolCall.name = function.value(QStringLiteral("name")).toString();
        // Arguments are a JSON object written as a string. An empty string
        // means no arguments.
        const QString arguments = function.value(QStringLiteral("arguments")).toString().trimmed();
        if (!arguments.isEmpty())
        {
            const QJsonDocument argumentsDocument = QJsonDocument::fromJson(arguments.toUtf8());
            toolCall.argumentsValid = argumentsDocument.isObject();
            toolCall.arguments = argumentsDocument.object();
        }
        result.toolCalls.push_back(toolCall);
    }
    result.succeeded = true;
    return result;
}
