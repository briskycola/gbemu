#pragma once

#include "Core/IO/LinkCable.hpp"
#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTcpServer>
#include <QTimer>

class QTcpSocket;

namespace tcp_link
{
    static constexpr int DEFAULT_PORT = 5738;
    static constexpr int CONNECT_TIMEOUT_MILLISECONDS = 10000;
    // Shows the other side we're there, and carries our clock
    static constexpr int HEARTBEAT_MILLISECONDS = 100;
    // Without anything received for this long, the connection is lost
    static constexpr int SILENCE_MILLISECONDS = 10000;
}

// Whether the cable is plugged in at both ends
enum class LinkState
{
    Unplugged,
    Hosting, // Waiting for a player to join
    Joining,
    Connected,
};

// Is told what happens on the connection
class LinkListener
{
    public:
        virtual ~LinkListener() = default;
        // The connection's state changed, with a text to show
        virtual void linkStateChanged(const QString &message) = 0;
        // The other player opened or closed a game
        virtual void partnerChanged() = 0;
        // The other player paused or resumed
        virtual void partnerPaused(bool paused) = 0;
        // Messages arrived, so a waiting game can go on
        virtual void linkDataReceived() = 0;
};

// Carries a LinkCable's messages to another bitrex over TCP. One player hosts
// and the other joins. Nothing here waits: Qt calls back when data arrives.
// How a connection goes: one side listens (host), the other connects (join),
// and both send Hello. From then on it behaves like a cable plugged in at both
// ends, whether or not games are running.
//
// TCP keeps the messages in order and complete, which the exchange relies on.
// Everything runs on the window's thread through Qt's signals, so there are no
// locks and the game and the network never run at the same time.
//
// What is sent and why is explained in Core/IO/LinkCable.hpp. Pan Docs:
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html
class TcpLinkCable final : public QObject
{
    private:
        LinkCable cable;
        LinkState state = LinkState::Unplugged;
        QTcpServer server;
        QTcpSocket *socket = nullptr;
        LinkDecoder decoder;
        bool greeted = false; // The other side said Hello
        QTimer heartbeat;
        QElapsedTimer sinceReceived;

        LinkListener *listener = nullptr;

        void useSocket(QTcpSocket *newSocket);
        void dropSocket();
        void socketConnected();
        void socketLost(const QString &reason);
        void socketFailed();
        void socketClosed();
        // A player is joining, while hosting
        void acceptConnections();
        void read();
        void handle(const LinkMessage &message);
        void send(const LinkMessage &message);
        void beat();
        void setState(LinkState newState, const QString &message);

    public:
        explicit TcpLinkCable(QObject *parent = nullptr);
        ~TcpLinkCable() override;

        // Who is told what happens on the connection
        void setListener(LinkListener *newListener) { listener = newListener; }

        LinkCable &linkCable() { return cable; }
        LinkState currentState() const { return state; }
        bool isConnected() const { return state == LinkState::Connected; }

        // Returns whether the port could be opened
        bool host(quint16 port);
        void join(const QString &address, quint16 port);
        void unplug();

        // Sends what the cable collected
        void sendPending();
        void sendPause(bool paused);
};
