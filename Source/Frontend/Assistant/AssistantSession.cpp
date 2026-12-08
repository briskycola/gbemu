#include "Frontend/Assistant/AssistantSession.hpp"
#include "Core/Emulator.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>
#include <QStandardPaths>

AssistantSession::AssistantSession(GameControl &control) : tools(control, *this), client(*this), control(control)
{
}

QJsonObject AssistantSession::message(const QString &role, const QString &content)
{
    return QJsonObject{{QStringLiteral("role"), role}, {QStringLiteral("content"), content}};
}

bool AssistantSession::isConfigured() const
{
    return !settings.baseURL.trimmed().isEmpty() && !settings.model.trimmed().isEmpty();
}

QString AssistantSession::systemPrompt() const
{
    QString prompt = QStringLiteral(
        "You are the assistant in the debugger of bitrex, a Game Boy, Game Boy Color and Super Game Boy emulator. "
        "The user is playing or debugging a game, and you can look at it and act on it with your tools: read and "
        "write memory and registers, disassemble code, set breakpoints and watchpoints, pause, step and resume, "
        "press the Game Boy's buttons, wait for frames, and reset the game.\n\n"
        "Guidelines:\n"
        "- Look before you act: check the game's state with get_game_info, read_memory or disassemble rather than "
        "guessing.\n"
        "- Write addresses and values in hex with a $, as in $C0A0. Game Boy memory: $0000-$7FFF cartridge ROM "
        "($4000-$7FFF switchable banks), $8000-$9FFF VRAM, $A000-$BFFF cartridge RAM, $C000-$DFFF work RAM, "
        "$FE00-$FE9F OAM, $FF00-$FF7F I/O registers, $FF80-$FFFE high RAM, $FFFF IE.\n"
        "- Buttons only work while the game runs. After pressing buttons, wait some frames if the game needs time "
        "to react, then check what changed.\n"
        "- Finding a value (such as lives or health) usually means reading work RAM before and after it changes in "
        "the game, and comparing.\n"
        "- reset, write_memory and set_registers ask the user first. If they decline, don't try again unless asked.\n"
        "- You can't see the screen. Work from memory, registers and code, and say so when that limits you.\n"
        "- Keep answers short and plain. Say what you did and what you found.");
    if (!ramMap.isEmpty())
    {
        prompt += QStringLiteral("\n\nThe user's RAM map of this game. Trust it for where things are in memory and "
                                 "how they are stored:\n\n") + ramMap;
    }
    return prompt;
}

bool AssistantSession::hasGame() const
{
    return control.currentEmulator() != nullptr;
}

void AssistantSession::setRAMMap(const QString &text)
{
    ramMap = text.trimmed().left(assistant_session::MAX_RAM_MAP_CHARACTERS);
}

QString AssistantSession::ramMapPath() const
{
    const Emulator *emulator = control.currentEmulator();
    if (!emulator) return QString();
    const CartridgeInfo &cartridgeInfo = emulator->getCartridgeInfo();
    // "SUPER MARIOLAND 2DF6.txt": the title, kept to safe characters, and the
    // global checksum, which tells versions of the game apart
    QString title = QString::fromStdString(cartridgeInfo.title).trimmed();
    title.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9 _-]")), QStringLiteral("_"));
    if (title.isEmpty()) title = QStringLiteral("Untitled");
    const QString name = QStringLiteral("%1 %2.txt").arg(title).arg(cartridgeInfo.globalChecksum, 4, 16, QLatin1Char('0')).toUpper();
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))
        .filePath(QStringLiteral("RAM maps/") + name);
}

void AssistantSession::loadRAMMap()
{
    QString text;
    QFile file(ramMapPath());
    if (!file.fileName().isEmpty() && file.open(QIODevice::ReadOnly | QIODevice::Text))
        text = QString::fromUtf8(file.readAll());
    setRAMMap(text);
}

bool AssistantSession::importRAMMap(const QString &path, QString &error)
{
    const QString destination = ramMapPath();
    if (destination.isEmpty())
    {
        error = QStringLiteral("Open a game first.");
        return false;
    }
    QFile source(path);
    if (!source.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        error = QStringLiteral("Could not read %1.").arg(QDir::toNativeSeparators(path));
        return false;
    }
    const QByteArray text = source.readAll();
    if (QString::fromUtf8(text).trimmed().isEmpty())
    {
        error = QStringLiteral("%1 is empty.").arg(QFileInfo(path).fileName());
        return false;
    }
    QFile copiedFile(destination);
    if (!QDir().mkpath(QFileInfo(destination).absolutePath()) || !copiedFile.open(QIODevice::WriteOnly | QIODevice::Truncate)
        || copiedFile.write(text) != text.size())
    {
        error = QStringLiteral("Could not save the RAM map in %1.").arg(QDir::toNativeSeparators(QFileInfo(destination).absolutePath()));
        return false;
    }
    copiedFile.close();
    loadRAMMap();
    return true;
}

void AssistantSession::removeRAMMap()
{
    const QString path = ramMapPath();
    if (!path.isEmpty()) QFile::remove(path);
    ramMap.clear();
}

void AssistantSession::setBusy(bool newBusy)
{
    if (busy == newBusy) return;
    busy = newBusy;
    if (listener) listener->busyChanged(busy);
}

void AssistantSession::send(const QString &text)
{
    if (busy || text.trimmed().isEmpty()) return;
    if (linked)
    {
        if (listener) listener->assistantFailed(linkedMessage());
        return;
    }
    if (!isConfigured())
    {
        if (listener) listener->assistantFailed(QStringLiteral("Choose a model and server in Settings > Assistant first."));
        return;
    }
    history.append(message(QStringLiteral("user"), text.trimmed()));
    trimHistory();
    rounds = 0;
    setBusy(true);
    request(true);
}

void AssistantSession::request(bool allowTools)
{
    QJsonArray messages{message(QStringLiteral("system"), systemPrompt())};
    for (const QJsonValue &entry : history) messages.append(entry);
    client.send(settings, messages, AssistantTools::definitions(), allowTools);
}

void AssistantSession::chatReplied(const ChatReply &reply)
{
    if (!reply.succeeded)
    {
        // The last user message got no answer; leave it, so trying again
        // with a new message keeps the context
        setBusy(false);
        if (listener) listener->assistantFailed(reply.error);
        return;
    }
    history.append(reply.message);
    if (!reply.content.trimmed().isEmpty() && listener) listener->assistantReplied(reply.content.trimmed());

    if (reply.toolCalls.empty())
    {
        setBusy(false);
        return;
    }
    pendingCalls = reply.toolCalls;
    nextCall = 0;
    // It was told not to call any more, and did anyway
    if (rounds >= assistant_session::MAX_ROUNDS)
    {
        skipRemainingCalls(QStringLiteral("Error: Too many tools in a row."));
        setBusy(false);
        if (listener)
            listener->assistantFailed(QStringLiteral("Stopped after %1 rounds of tools.").arg(assistant_session::MAX_ROUNDS));
        return;
    }
    rounds++;
    runNextCall();
}

void AssistantSession::runNextCall()
{
    if (nextCall >= pendingCalls.size())
    {
        pendingCalls.clear();
        // Past the limit, the model has to answer with what it has
        request(rounds < assistant_session::MAX_ROUNDS);
        return;
    }

    const ToolCall call = pendingCalls[nextCall];
    if (!call.argumentsValid)
    {
        finishCall(call, ToolResult::failed(QStringLiteral("The arguments weren't a JSON object.")));
        return;
    }
    if (AssistantTools::isRisky(call.name) && listener)
    {
        const int callGeneration = generation;
        const bool allowed = listener->allowAction(AssistantTools::describe(call.name, call.arguments));
        // Stopped or cleared while the user was asked
        if (callGeneration != generation) return;
        if (!allowed)
        {
            finishCall(call, ToolResult::failed(QStringLiteral("The user declined.")));
            return;
        }
    }
    tools.call(call.name, call.arguments);
}

void AssistantSession::toolFinished(const ToolResult &result)
{
    // stop() and clear() cancel the running tool, so this is the call in progress
    if (nextCall >= pendingCalls.size()) return;
    const ToolCall finishedCall = pendingCalls[nextCall];
    finishCall(finishedCall, result);
}

void AssistantSession::finishCall(const ToolCall &call, const ToolResult &result)
{
    if (listener) listener->toolRan(AssistantTools::describe(call.name, call.arguments), result.error, result.text);
    QJsonObject answer = message(QStringLiteral("tool"),
                                 result.error ? QStringLiteral("Error: ") + result.text : result.text);
    answer[QStringLiteral("tool_call_id")] = call.id;
    history.append(answer);
    nextCall++;
    runNextCall();
}

void AssistantSession::skipRemainingCalls(const QString &reason)
{
    for (; nextCall < pendingCalls.size(); nextCall++)
    {
        QJsonObject answer = message(QStringLiteral("tool"), reason);
        answer[QStringLiteral("tool_call_id")] = pendingCalls[nextCall].id;
        history.append(answer);
    }
    pendingCalls.clear();
    nextCall = 0;
}

QString AssistantSession::linkedMessage()
{
    return QStringLiteral("The assistant is off while the link cable is in use, since pausing, stepping or "
                          "resetting this game would also hold up the other player's. Disconnect from the Link "
                          "menu to use it.");
}

void AssistantSession::setLinked(bool newLinked)
{
    if (linked == newLinked) return;
    linked = newLinked;
    if (linked && busy)
    {
        stop();
        if (listener) listener->assistantFailed(linkedMessage());
    }
}

void AssistantSession::stop()
{
    if (!busy) return;
    generation++;
    client.abort();
    tools.cancel();
    skipRemainingCalls(QStringLiteral("Error: Stopped by the user."));
    setBusy(false);
}

void AssistantSession::clear()
{
    generation++;
    client.abort();
    tools.cancel();
    pendingCalls.clear();
    nextCall = 0;
    history = QJsonArray();
    setBusy(false);
}

// Drops the oldest exchanges, each from a user message up to the next, so no
// tool answer is left without the call it answers
void AssistantSession::trimHistory()
{
    while (history.size() > assistant_session::MAX_HISTORY_MESSAGES)
    {
        int next = -1;
        for (int index = 1; index < history.size(); index++)
        {
            if (history.at(index).toObject().value(QStringLiteral("role")).toString() == QStringLiteral("user"))
            {
                next = index;
                break;
            }
        }
        // A single exchange longer than the limit is kept whole
        if (next < 0) return;
        for (int index = 0; index < next; index++) history.removeFirst();
    }
}
