#pragma once

#include "Frontend/Assistant/AssistantSession.hpp"
#include <QString>
#include <QWidget>

namespace assistant_view
{
    // How much of a tool's result the log shows; the model sees all of it
    static constexpr int MAX_RESULT_CHARACTERS = 160;
}

class QAction;
class QLabel;
class QLineEdit;
class QPushButton;
class QTextBrowser;

// The debugger's Assistant tab: a chat with a language model that can look
// at the game and act on it. The log shows each message and each action the
// model took. Nothing here is saved: Clear, or closing bitrex, forgets it.
class AssistantView final : public QWidget, private AssistantListener
{
    private:
        AssistantSession &session;
        QTextBrowser *conversationLog;
        QLineEdit *input;
        QPushButton *sendButton;
        QPushButton *stopButton;
        QPushButton *clearButton;
        QPushButton *ramMapButton;
        QAction *removeRAMMapAction;
        QLabel *status;

        // Text as HTML, keeping its line breaks
        static QString escaped(const QString &text);
        void send();
        void stop();
        // Forgets the conversation and empties the log
        void clearConversation();
        void append(const QString &html);

        // AssistantListener: shows what the session does in the log
        void assistantReplied(const QString &text) override;
        void toolRan(const QString &action, bool error, const QString &result) override;
        void assistantFailed(const QString &message) override;
        void busyChanged(bool busy) override;
        bool allowAction(const QString &action) override;
        // Asks for a RAM map file and keeps it for the open game
        void loadRAMMap();
        void removeRAMMap();

    public:
        explicit AssistantView(AssistantSession &session, QWidget *parent = nullptr);

        // Says whether the assistant is set up and whether the game has a RAM
        // map, after the settings or the game change
        void settingsChanged();
        // Turns the assistant off while the link cable is in use, and back on
        void setLinked(bool linked);
};
