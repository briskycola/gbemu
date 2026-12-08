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
                      bool allowTools, Done done)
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

    QNetworkReply *sent = manager.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    reply = sent;
    QObject::connect(sent, &QNetworkReply::finished, sent, [this, sent, done = std::move(done)]
        {
            sent->deleteLater();
            // Aborted: abort() already let go of it
            if (reply != sent) return;
            reply.clear();
            const int status = sent->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QString networkError = sent->error() == QNetworkReply::NoError ? QString() : sent->errorString();
            done(parse(status, sent->readAll(), networkError));
        });
}

void ChatClient::abort()
{
    if (reply.isNull()) return;
    QNetworkReply *running = reply;
    reply.clear();
    running->abort();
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
            const QJsonDocument parsed = QJsonDocument::fromJson(arguments.toUtf8());
            toolCall.argumentsValid = parsed.isObject();
            toolCall.arguments = parsed.object();
        }
        result.toolCalls.push_back(toolCall);
    }
    result.ok = true;
    return result;
}
