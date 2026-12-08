#include "Frontend/Debugger/AssistantView.hpp"
#include "Frontend/Assistant/AssistantSession.hpp"
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollBar>
#include <QTextBrowser>
#include <QVBoxLayout>

AssistantView::AssistantView(AssistantSession &session, QWidget *parent) : QWidget(parent), session(session)
{
    log = new QTextBrowser;
    log->setOpenLinks(false);
    input = new QLineEdit;
    input->setPlaceholderText(tr("Ask about the game, or tell it what to do…"));
    sendButton = new QPushButton(tr("Send"));
    stopButton = new QPushButton(tr("Stop"));
    clearButton = new QPushButton(tr("Clear"));
    clearButton->setToolTip(tr("Forget the conversation. It is never saved."));
    ramMapButton = new QPushButton(tr("RAM Map"));
    ramMapButton->setToolTip(tr("Give the assistant a map of what this game keeps where in memory"));
    QMenu *ramMapMenu = new QMenu(ramMapButton);
    ramMapMenu->addAction(tr("Load…"), this, &AssistantView::loadRAMMap);
    removeRAMMapAction = ramMapMenu->addAction(tr("Remove"), this, &AssistantView::removeRAMMap);
    ramMapButton->setMenu(ramMapMenu);
    status = new QLabel;
    status->setWordWrap(true);

    connect(input, &QLineEdit::returnPressed, this, &AssistantView::send);
    connect(sendButton, &QPushButton::clicked, this, &AssistantView::send);
    connect(stopButton, &QPushButton::clicked, this, [this] { this->session.stop(); });
    connect(clearButton, &QPushButton::clicked, this, [this]
        {
            this->session.clear();
            log->clear();
            settingsChanged();
        });

    QHBoxLayout *row = new QHBoxLayout;
    row->addWidget(input, 1);
    row->addWidget(sendButton);
    row->addWidget(stopButton);
    row->addWidget(clearButton);
    row->addWidget(ramMapButton);
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(log, 1);
    layout->addWidget(status);
    layout->addLayout(row);

    session.setOnReply([this](const QString &text)
        {
            append(QStringLiteral("<p><b>%1</b> %2</p>").arg(tr("Assistant:"), escaped(text)));
        });
    session.setOnAction([this](const QString &action, bool error, const QString &result)
        {
            QString shown = result.left(assistant_view::MAX_RESULT_CHARACTERS);
            if (result.size() > assistant_view::MAX_RESULT_CHARACTERS) shown += QStringLiteral("…");
            const QString color = error ? QStringLiteral("#C62828") : QStringLiteral("#6A6A6A");
            append(QStringLiteral("<p style=\"color:%1\">▸ %2<br><small>%3</small></p>")
                .arg(color, escaped(action), escaped(shown)));
        });
    session.setOnError([this](const QString &message)
        {
            append(QStringLiteral("<p style=\"color:#C62828\">%1</p>").arg(escaped(message)));
        });
    session.setOnBusyChanged([this](bool busy) { busyChanged(busy); });
    session.setConfirm([this](const QString &action, std::function<void(bool)> answer)
        {
            const QMessageBox::StandardButton choice = QMessageBox::question(
                this, tr("Assistant"), tr("The assistant wants to:\n\n%1\n\nAllow it?").arg(action),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            answer(choice == QMessageBox::Yes);
        });

    busyChanged(false);
}

QString AssistantView::escaped(const QString &text)
{
    QString html = text.toHtmlEscaped();
    html.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
    return html;
}

void AssistantView::loadRAMMap()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Load RAM Map"), QString(),
                                                      tr("Text files (*.txt *.md);;All files (*)"));
    if (path.isEmpty()) return;
    QString error;
    if (!session.importRAMMap(path, error)) QMessageBox::warning(this, tr("Load RAM Map"), error);
    settingsChanged();
}

void AssistantView::removeRAMMap()
{
    session.removeRAMMap();
    settingsChanged();
}

void AssistantView::send()
{
    const QString text = input->text().trimmed();
    if (text.isEmpty() || session.isBusy() || session.isLinked()) return;
    if (!session.isConfigured())
    {
        settingsChanged();
        return;
    }
    input->clear();
    append(QStringLiteral("<p><b>%1</b> %2</p>").arg(tr("You:"), escaped(text)));
    session.send(text);
}

void AssistantView::append(const QString &html)
{
    log->append(html);
    log->verticalScrollBar()->setValue(log->verticalScrollBar()->maximum());
}

void AssistantView::busyChanged(bool busy)
{
    input->setEnabled(!session.isLinked());
    sendButton->setEnabled(!busy && !session.isLinked());
    stopButton->setEnabled(busy);
    if (busy) status->setText(tr("Working…"));
    else settingsChanged();
}

void AssistantView::setLinked(bool linked)
{
    session.setLinked(linked);
    busyChanged(session.isBusy());
}

void AssistantView::settingsChanged()
{
    ramMapButton->setEnabled(session.hasGame());
    removeRAMMapAction->setEnabled(session.hasRAMMap());
    if (session.isBusy()) return;
    if (session.isLinked())
    {
        status->setText(AssistantSession::linkedMessage());
        return;
    }
    if (!session.isConfigured())
    {
        status->setText(tr("Choose a server and model in Settings > Assistant to use the assistant."));
        return;
    }
    const QString key = session.getSettings().effectiveAPIKey().isEmpty()
        ? tr(" (no API key)") : QString();
    const QString map = session.hasRAMMap() ? tr(", RAM map loaded") : QString();
    status->setText(tr("Model: %1%2%3").arg(session.getSettings().model, key, map));
}
