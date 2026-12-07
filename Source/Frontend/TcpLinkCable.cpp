#include "Frontend/TcpLinkCable.hpp"
#include <QHostAddress>
#include <QTcpSocket>
#include <vector>

TcpLinkCable::TcpLinkCable(QObject *parent) : QObject(parent)
{
    connect(&server, &QTcpServer::newConnection, this, &TcpLinkCable::acceptConnections);
    heartbeat.setInterval(tcp_link::HEARTBEAT_MILLISECONDS);
    connect(&heartbeat, &QTimer::timeout, this, &TcpLinkCable::beat);
}

TcpLinkCable::~TcpLinkCable()
{
    listener = nullptr;
    unplug();
}

void TcpLinkCable::acceptConnections()
{
    while (QTcpSocket *joined = server.nextPendingConnection())
    {
        // Only two can play
        if (socket || state != LinkState::Hosting)
        {
            joined->abort();
            joined->deleteLater();
            continue;
        }
        useSocket(joined);
        socketConnected();
    }
}

// Listens for the other player. Returns at once; newConnection follows later.
bool TcpLinkCable::host(quint16 port)
{
    unplug();
    if (!server.listen(QHostAddress::Any, port)) return false;
    setState(LinkState::Hosting, tr("Waiting for a player to join on port %1").arg(server.serverPort()));
    return true;
}

// Connects to a host. Returns at once; connected or errorOccurred follows later.
void TcpLinkCable::join(const QString &address, quint16 port)
{
    unplug();
    setState(LinkState::Joining, tr("Connecting to %1...").arg(address));
    useSocket(new QTcpSocket(this));
    socket->connectToHost(address, port);
}

// Pulls the cable out. A transfer in progress receives 1 bits.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#disconnects
void TcpLinkCable::unplug()
{
    if (state == LinkState::Unplugged) return;
    if (socket && greeted)
    {
        send(LinkMessage::bye());
    }
    dropSocket();
    server.close();
    cable.disconnected();
    setState(LinkState::Unplugged, tr("Link cable disconnected"));
}

void TcpLinkCable::useSocket(QTcpSocket *newSocket)
{
    socket = newSocket;
    greeted = false;
    decoder = LinkDecoder();
    sinceReceived.start();
    heartbeat.start();
    connect(socket, &QTcpSocket::connected, this, &TcpLinkCable::socketConnected);
    connect(socket, &QTcpSocket::readyRead, this, &TcpLinkCable::read);
    connect(socket, &QTcpSocket::errorOccurred, this, &TcpLinkCable::socketFailed);
    connect(socket, &QTcpSocket::disconnected, this, &TcpLinkCable::socketClosed);
}

void TcpLinkCable::socketFailed()
{
    socketLost(socket->errorString());
}

void TcpLinkCable::socketClosed()
{
    socketLost(tr("the connection was closed"));
}

// May run inside one of the socket's own signals, so Qt deletes it later
void TcpLinkCable::dropSocket()
{
    if (!socket) return;
    heartbeat.stop();
    socket->disconnect(this);
    // Sends what is left (a Bye) and then closes
    socket->flush();
    socket->disconnectFromHost();
    socket->deleteLater();
    socket = nullptr;
    greeted = false;
}

void TcpLinkCable::socketConnected()
{
    // Messages are tiny, so don't hold them back to fill a packet
    socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
    send(LinkMessage::hello());
}

void TcpLinkCable::socketLost(const QString &reason)
{
    const bool wasGreeted = greeted;
    dropSocket();
    // Something other than bitrex connected, so keep waiting for the player
    if (state == LinkState::Hosting && !wasGreeted) return;

    const bool wasJoining = state == LinkState::Joining;
    server.close();
    cable.disconnected();
    const QString text = wasJoining ? tr("Could not connect: %1") : tr("Link cable disconnected: %1");
    setState(LinkState::Unplugged, text.arg(reason));
}

// Data arrived. Everything that is there is handled, then a waiting game is
// run on, right here rather than at the next frame, since every byte the games
// exchange waits for one of these.
void TcpLinkCable::read()
{
    const QByteArray bytes = socket->readAll();
    sinceReceived.restart();
    decoder.add(reinterpret_cast<const uint8_t *>(bytes.constData()), static_cast<size_t>(bytes.size()));
    while (socket)
    {
        LinkMessage message;
        if (!decoder.tryToGetMessage(message)) break;
        handle(message);
    }
    if (socket && decoder.failed())
    {
        socketLost(tr("the other side isn't a compatible bitrex"));
        return;
    }
    sendPending();
    if (listener) listener->linkDataReceived();
}

void TcpLinkCable::handle(const LinkMessage &message)
{
    // Hello comes first, and only once
    if (greeted == (message.getType() == LinkMessageType::Hello))
    {
        socketLost(tr("the other side sent something unexpected"));
        return;
    }

    switch (message.getType())
    {
        case LinkMessageType::Hello:
            greeted = true;
            server.close();
            cable.connected();
            setState(LinkState::Connected, tr("Link cable connected"));
            break;
        case LinkMessageType::Bye:
            socketLost(tr("the other player disconnected"));
            break;
        case LinkMessageType::Pause:
            if (listener) listener->partnerPaused(message.isPaused());
            break;
        default:
            if (!cable.receive(message)) socketLost(tr("the other side sent something unexpected"));
            else if (message.getType() == LinkMessageType::State && listener) listener->partnerChanged();
            break;
    }
}

void TcpLinkCable::send(const LinkMessage &message)
{
    if (!socket) return;
    const std::vector<uint8_t> bytes = message.encode();
    socket->write(reinterpret_cast<const char *>(bytes.data()), static_cast<qint64>(bytes.size()));
}

// Sends what the game's serial port put in the cable's outbox. The window calls
// this whenever the emulator returns, so sockets are never used while it runs.
void TcpLinkCable::sendPending()
{
    if (!socket || !greeted) return;
    const std::vector<LinkMessage> messages = cable.takeOutgoing();
    if (messages.empty()) return;
    for (const LinkMessage &message : messages) send(message);
    // Don't wait for the event loop
    if (socket) socket->flush();
}

void TcpLinkCable::sendPause(bool paused)
{
    if (!greeted) return;
    send(LinkMessage::pause(paused));
}

// Sent even while the game is paused. A pulled network cable closes nothing,
// so silence is the only sign of it. Games have timeouts of their own for a
// partner that stops clocking.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#timeouts
void TcpLinkCable::beat()
{
    const int limit = greeted ? tcp_link::SILENCE_MILLISECONDS : tcp_link::CONNECT_TIMEOUT_MILLISECONDS;
    if (sinceReceived.elapsed() > limit)
    {
        socketLost(tr("the other side doesn't answer"));
        return;
    }
    cable.sendClock();
    sendPending();
}

void TcpLinkCable::setState(LinkState newState, const QString &message)
{
    state = newState;
    if (listener) listener->linkStateChanged(message);
}
