#include "Frontend/Debugger/MemoryView.hpp"
#include "Core/Emulator.hpp"
#include "Frontend/Debugger/Hex.hpp"
#include "Frontend/Debugger/Places.hpp"
#include <QFontDatabase>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QWheelEvent>
#include <algorithm>

MemoryView::MemoryView(const Debugger &debugger, QWidget *parent) :
    QAbstractScrollArea(parent),
    debugger(debugger)
{
    setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    setFocusPolicy(Qt::StrongFocus);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    verticalScrollBar()->setRange(0, memory_view::ROWS - 1);
    verticalScrollBar()->setValue(cursor / memory_view::BYTES_PER_ROW);
}

void MemoryView::setEmulator(Emulator *newEmulator)
{
    emulator = newEmulator;
    typedHighNibble = false;
    viewport()->update();
}

void MemoryView::refresh()
{
    viewport()->update();
}

int MemoryView::lineHeight() const
{
    return fontMetrics().height();
}

int MemoryView::characterWidth() const
{
    return fontMetrics().horizontalAdvance(QLatin1Char('0'));
}

int MemoryView::visibleRows() const
{
    return std::max(1, viewport()->height() / lineHeight());
}

int MemoryView::firstRow() const
{
    return verticalScrollBar()->value();
}

int MemoryView::byteColumn(int byteIndex)
{
    return memory_view::ADDRESS_CHARACTERS + byteIndex * memory_view::BYTE_CHARACTERS
        + (byteIndex >= memory_view::BYTES_PER_ROW / 2 ? 1 : 0);
}

int MemoryView::textColumn()
{
    return byteColumn(memory_view::BYTES_PER_ROW) + memory_view::TEXT_GAP;
}

void MemoryView::goTo(uint16_t address)
{
    cursor = address;
    typedHighNibble = false;
    verticalScrollBar()->setValue(address / memory_view::BYTES_PER_ROW);
    viewport()->update();
}

void MemoryView::askGoTo()
{
    bool accepted = false;
    const QString text = QInputDialog::getText(this, tr("Go To"), tr("Address (hex) or label:"), QLineEdit::Normal,
                                               hex::word(cursor), &accepted);
    uint16_t address = 0;
    if (accepted && places::parse(debugger, text, address)) goTo(address);
}

void MemoryView::moveCursor(int bytes)
{
    cursor = static_cast<uint16_t>(std::clamp(static_cast<int>(cursor) + bytes, 0, 0xFFFF));
    typedHighNibble = false;
    ensureCursorVisible();
    viewport()->update();
}

void MemoryView::ensureCursorVisible()
{
    const int row = cursor / memory_view::BYTES_PER_ROW;
    if (row < firstRow()) verticalScrollBar()->setValue(row);
    else if (row >= firstRow() + visibleRows()) verticalScrollBar()->setValue(row - visibleRows() + 1);
}

void MemoryView::typeDigit(uint8_t digit)
{
    if (!typedHighNibble)
    {
        highNibble = digit;
        typedHighNibble = true;
        viewport()->update();
        return;
    }
    emulator->poke(cursor, static_cast<uint8_t>(highNibble << 4 | digit));
    typedHighNibble = false;
    if (cursor < 0xFFFF) cursor++;
    ensureCursorVisible();
    viewport()->update();
    if (listener) listener->memoryEdited();
}

void MemoryView::paintEvent(QPaintEvent *)
{
    QPainter painter(viewport());
    if (!emulator)
    {
        painter.drawText(viewport()->rect(), Qt::AlignCenter, tr("No game"));
        return;
    }

    const int height = lineHeight();
    const int width = characterWidth();
    const int left = -horizontalScrollBar()->value();
    const QColor text = palette().color(QPalette::Text);
    const QColor dimColor = palette().color(QPalette::PlaceholderText);
    const QColor highlight = palette().color(QPalette::Highlight);
    const QColor highlightedText = palette().color(QPalette::HighlightedText);

    for (int row = 0; row <= visibleRows() && firstRow() + row < memory_view::ROWS; row++)
    {
        const int rowY = row * height;
        const uint16_t rowAddress = static_cast<uint16_t>((firstRow() + row) * memory_view::BYTES_PER_ROW);
        painter.setPen(dimColor);
        painter.drawText(QRect(left, rowY, width * memory_view::ADDRESS_CHARACTERS, height), Qt::AlignVCenter,
                         hex::word(rowAddress));

        QString characters;
        for (int byteIndex = 0; byteIndex < memory_view::BYTES_PER_ROW; byteIndex++)
        {
            const uint16_t address = static_cast<uint16_t>(rowAddress + byteIndex);
            const uint8_t value = emulator->peek(address);
            const QRect byteRect(left + byteColumn(byteIndex) * width, rowY, width * 2, height);
            QString shown = hex::byte(value);
            if (address == cursor)
            {
                painter.fillRect(byteRect, hasFocus() ? highlight : highlight.lighter(150));
                painter.setPen(highlightedText);
                if (typedHighNibble) shown = hex::byte(highNibble).right(1) + QLatin1Char('_');
            }
            else
            {
                painter.setPen(text);
            }
            painter.drawText(byteRect, Qt::AlignVCenter, shown);
            characters += value >= ' ' && value <= '~' ? QChar(value) : QChar(0x00B7); // ·
        }
        painter.setPen(dimColor);
        painter.drawText(QRect(left + textColumn() * width, rowY, width * memory_view::BYTES_PER_ROW, height),
                         Qt::AlignVCenter, characters);
    }
}

void MemoryView::keyPressEvent(QKeyEvent *event)
{
    if (!emulator)
    {
        QAbstractScrollArea::keyPressEvent(event);
        return;
    }
    const QString typedText = event->text();
    bool isDigit = false;
    const uint digit = typedText.size() == 1 ? typedText.toUInt(&isDigit, 16) : 0;

    if (event->matches(QKeySequence::MoveToPreviousChar)) moveCursor(-1);
    else if (event->matches(QKeySequence::MoveToNextChar)) moveCursor(1);
    else if (event->matches(QKeySequence::MoveToPreviousLine)) moveCursor(-memory_view::BYTES_PER_ROW);
    else if (event->matches(QKeySequence::MoveToNextLine)) moveCursor(memory_view::BYTES_PER_ROW);
    else if (event->matches(QKeySequence::MoveToPreviousPage)) moveCursor(-memory_view::BYTES_PER_ROW * visibleRows());
    else if (event->matches(QKeySequence::MoveToNextPage)) moveCursor(memory_view::BYTES_PER_ROW * visibleRows());
    else if (isDigit && !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)))
        typeDigit(static_cast<uint8_t>(digit));
    else
    {
        QAbstractScrollArea::keyPressEvent(event);
        return;
    }
    event->accept();
}

void MemoryView::mousePressEvent(QMouseEvent *event)
{
    if (!emulator || event->button() != Qt::LeftButton) return;
    const int row = static_cast<int>(event->position().y()) / lineHeight();
    const int column = (static_cast<int>(event->position().x()) + horizontalScrollBar()->value()) / characterWidth();
    for (int byteIndex = 0; byteIndex < memory_view::BYTES_PER_ROW; byteIndex++)
    {
        const bool onHex = column >= byteColumn(byteIndex) && column < byteColumn(byteIndex) + memory_view::BYTE_CHARACTERS;
        const bool onText = column == textColumn() + byteIndex;
        if (!onHex && !onText) continue;
        const int address = (firstRow() + row) * memory_view::BYTES_PER_ROW + byteIndex;
        if (address > 0xFFFF) return;
        cursor = static_cast<uint16_t>(address);
        typedHighNibble = false;
        viewport()->update();
        return;
    }
}

void MemoryView::wheelEvent(QWheelEvent *event)
{
    const int steps = event->angleDelta().y() / QWheelEvent::DefaultDeltasPerStep;
    verticalScrollBar()->setValue(firstRow() - steps * memory_view::WHEEL_ROWS);
    event->accept();
}

void MemoryView::resizeEvent(QResizeEvent *event)
{
    QAbstractScrollArea::resizeEvent(event);
    verticalScrollBar()->setRange(0, memory_view::ROWS - visibleRows());
    verticalScrollBar()->setPageStep(visibleRows());
    const int contentWidth = (textColumn() + memory_view::BYTES_PER_ROW) * characterWidth();
    horizontalScrollBar()->setRange(0, std::max(0, contentWidth - viewport()->width()));
    horizontalScrollBar()->setPageStep(viewport()->width());
}

void MemoryView::scrollContentsBy(int, int)
{
    viewport()->update();
}
