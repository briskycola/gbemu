#include "Frontend/Debugger/DisassemblyView.hpp"
#include "Core/Emulator.hpp"
#include "Debugger/Debugger.hpp"
#include "Debugger/Disassembler.hpp"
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
#include <array>

DisassemblyView::DisassemblyView(Debugger &debugger, QWidget *parent) :
    QAbstractScrollArea(parent),
    debugger(debugger)
{
    setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    setFocusPolicy(Qt::StrongFocus);
    verticalScrollBar()->setRange(0, 0xFFFF);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
}

void DisassemblyView::setEmulator(Emulator *newEmulator)
{
    emulator = newEmulator;
    showsPC = false;
    viewport()->update();
}

int DisassemblyView::lineHeight() const
{
    return fontMetrics().height();
}

int DisassemblyView::characterWidth() const
{
    return fontMetrics().horizontalAdvance(QLatin1Char('0'));
}

int DisassemblyView::visibleRows() const
{
    return std::max(1, viewport()->height() / lineHeight());
}

std::vector<DisassemblyView::Row> DisassemblyView::layoutRows() const
{
    std::vector<Row> rows;
    if (!emulator) return rows;
    uint16_t address = top;
    while (static_cast<int>(rows.size()) <= visibleRows())
    {
        if (!debugger.labelAt(address).empty()) rows.push_back({address, true});
        rows.push_back({address, false});
        address = nextAddress(address);
    }
    return rows;
}

std::vector<uint16_t> DisassemblyView::visibleAddresses() const
{
    std::vector<uint16_t> addresses;
    const std::vector<Row> rows = layoutRows();
    for (int line = 0; line < visibleRows() && line < static_cast<int>(rows.size()); line++)
        if (!rows[static_cast<size_t>(line)].isLabel) addresses.push_back(rows[static_cast<size_t>(line)].address);
    return addresses;
}

bool DisassemblyView::isVisible(uint16_t address) const
{
    const std::vector<uint16_t> addresses = visibleAddresses();
    return std::find(addresses.begin(), addresses.end(), address) != addresses.end();
}

uint16_t DisassemblyView::nextAddress(uint16_t address) const
{
    return static_cast<uint16_t>(address + Disassembler::length(emulator->peek(address)));
}

uint16_t DisassemblyView::previousAddress(uint16_t address) const
{
    if (address == 0) return 0;
    const int start = std::max(0, address - disassembly_view::SYNC_BYTES);
    for (int from = start; from < address; from++)
    {
        int current = from;
        int previous = from;
        while (current < address)
        {
            previous = current;
            current += Disassembler::length(emulator->peek(static_cast<uint16_t>(current)));
        }
        if (current == address) return static_cast<uint16_t>(previous);
    }
    return static_cast<uint16_t>(address - 1);
}

void DisassemblyView::scrollTo(uint16_t newTop)
{
    top = newTop;
    // Moving the scroll bar calls scrollContentsBy(), which repaints
    if (verticalScrollBar()->value() != newTop) verticalScrollBar()->setValue(newTop);
    else viewport()->update();
}

void DisassemblyView::scrollLines(int lines)
{
    if (!emulator) return;
    uint16_t address = top;
    for (int step = 0; step < lines; step++) address = nextAddress(address);
    for (int step = 0; step > lines; step--) address = previousAddress(address);
    scrollTo(address);
}

// Moves the cursor by instructions, scrolling to keep it on screen
void DisassemblyView::moveCursor(int lines)
{
    if (!emulator) return;
    if (!isVisible(cursor)) cursor = top;

    for (int step = 0; step < lines; step++)
    {
        cursor = nextAddress(cursor);
        // Scroll until it is wholly on screen (or at the top, if even that
        // doesn't fit with its label)
        while (!isVisible(cursor) && top != cursor) top = nextAddress(top);
    }
    for (int step = 0; step > lines; step--)
    {
        if (cursor == top)
        {
            top = previousAddress(top);
            cursor = top;
            continue;
        }
        const std::vector<uint16_t> addresses = visibleAddresses();
        const std::vector<uint16_t>::const_iterator cursorEntry = std::find(addresses.begin(), addresses.end(), cursor);
        cursor = cursorEntry == addresses.begin() || cursorEntry == addresses.end() ? top : *(cursorEntry - 1);
    }
    scrollTo(top);
}

void DisassemblyView::showPC(uint16_t address)
{
    pc = address;
    showsPC = true;
    cursor = address;
    if (isVisible(address))
    {
        viewport()->update();
        return;
    }
    uint16_t newTop = address;
    for (int line = 0; line < disassembly_view::LINES_BEFORE_PC; line++) newTop = previousAddress(newTop);
    scrollTo(newTop);
}

void DisassemblyView::hidePC()
{
    showsPC = false;
    viewport()->update();
}

void DisassemblyView::goTo(uint16_t address)
{
    cursor = address;
    scrollTo(address);
}

void DisassemblyView::askGoTo()
{
    bool accepted = false;
    const QString text = QInputDialog::getText(this, tr("Go To"), tr("Address (hex) or label:"), QLineEdit::Normal,
                                               hex::word(cursor), &accepted);
    uint16_t address = 0;
    if (accepted && places::parse(debugger, text, address)) goTo(address);
}

void DisassemblyView::toggleBreakpointAtCursor()
{
    if (!emulator) return;
    debugger.toggleBreakpoint(cursor);
    viewport()->update();
    if (listener) listener->breakpointsChanged();
}

void DisassemblyView::paintEvent(QPaintEvent *)
{
    QPainter painter(viewport());
    if (!emulator)
    {
        painter.drawText(viewport()->rect(), Qt::AlignCenter, tr("No game"));
        return;
    }

    const int height = lineHeight();
    const int width = characterWidth();
    const QColor highlight = palette().color(QPalette::Highlight);
    QColor pcBackground = highlight;
    pcBackground.setAlpha(70);
    const QColor breakpointBackground(220, 50, 50, 50);
    const QColor breakpointMark(220, 40, 40);
    const QColor labelColor = palette().color(QPalette::Link);

    const std::vector<Row> rows = layoutRows();
    for (size_t line = 0; line < rows.size(); line++)
    {
        const uint16_t address = rows[line].address;
        const QRect rowRect(0, static_cast<int>(line) * height, viewport()->width(), height);
        const int textLeft = width * disassembly_view::MARK_CHARACTERS;

        if (rows[line].isLabel)
        {
            painter.setPen(labelColor);
            painter.drawText(QRect(textLeft, rowRect.top(), viewport()->width(), height), Qt::AlignVCenter,
                             QString::fromStdString(debugger.labelAt(address)) + QLatin1Char(':'));
            continue;
        }

        const Instruction instruction = debugger.disassemble(address);
        const bool isCursor = address == cursor && hasFocus();
        const bool isPC = showsPC && address == pc;
        const Breakpoint *breakpoint = debugger.breakpointAt(address);
        const bool isBreakpoint = breakpoint && breakpoint->enabled;

        if (isCursor) painter.fillRect(rowRect, highlight);
        else if (isPC) painter.fillRect(rowRect, pcBackground);
        else if (isBreakpoint) painter.fillRect(rowRect, breakpointBackground);
        if (address == cursor && !hasFocus())
        {
            painter.setPen(QPen(highlight, 1, Qt::DotLine));
            painter.drawRect(rowRect.adjusted(0, 0, -1, -1));
        }

        if (breakpoint)
        {
            // Filled when enabled, hollow when not
            const int size = std::min(height * 2 / 3, width * 5 / 4);
            const QRect dot(width / 4, rowRect.top() + (height - size) / 2, size, size);
            painter.setPen(breakpoint->enabled ? QPen(Qt::NoPen) : QPen(breakpointMark, 1.5));
            painter.setBrush(breakpoint->enabled ? QBrush(breakpointMark) : QBrush(Qt::NoBrush));
            painter.drawEllipse(dot);
            painter.setBrush(Qt::NoBrush);
        }

        const QColor textColor = palette().color(isCursor ? QPalette::HighlightedText : QPalette::Text);
        if (isPC)
        {
            // An arrow pointing at the instruction
            const int arrowTop = rowRect.top() + height / 5;
            const int arrowBottom = rowRect.bottom() - height / 5;
            const std::array<QPoint, 3> arrow =
            {
                QPoint(width * 3 / 2, arrowTop),
                QPoint(width * 3 / 2, arrowBottom),
                QPoint(width * 5 / 2, (arrowTop + arrowBottom) / 2),
            };
            painter.setPen(Qt::NoPen);
            painter.setBrush(textColor);
            painter.drawPolygon(arrow.data(), static_cast<int>(arrow.size()));
            painter.setBrush(Qt::NoBrush);
        }
        painter.setPen(textColor);

        QString bytes;
        for (uint8_t byteIndex = 0; byteIndex < instruction.length; byteIndex++) bytes += hex::byte(instruction.bytes[byteIndex]) + QLatin1Char(' ');
        int textX = textLeft;
        painter.drawText(QRect(textX, rowRect.top(), viewport()->width(), height), Qt::AlignVCenter,
                         places::current(debugger, address));
        textX += width * disassembly_view::ADDRESS_CHARACTERS;
        painter.drawText(QRect(textX, rowRect.top(), viewport()->width(), height), Qt::AlignVCenter, bytes);
        textX += width * disassembly_view::BYTES_CHARACTERS;
        painter.drawText(QRect(textX, rowRect.top(), viewport()->width(), height), Qt::AlignVCenter,
                         QString::fromStdString(instruction.text));
    }
}

void DisassemblyView::keyPressEvent(QKeyEvent *event)
{
    if (event->matches(QKeySequence::MoveToPreviousLine)) moveCursor(-1);
    else if (event->matches(QKeySequence::MoveToNextLine)) moveCursor(1);
    else if (event->matches(QKeySequence::MoveToPreviousPage)) moveCursor(-visibleRows());
    else if (event->matches(QKeySequence::MoveToNextPage)) moveCursor(visibleRows());
    else
    {
        QAbstractScrollArea::keyPressEvent(event);
        return;
    }
    event->accept();
}

void DisassemblyView::mousePressEvent(QMouseEvent *event)
{
    if (!emulator || event->button() != Qt::LeftButton) return;
    const std::vector<Row> rows = layoutRows();
    const int line = static_cast<int>(event->position().y()) / lineHeight();
    if (line < 0 || line >= static_cast<int>(rows.size())) return;
    // A label's line selects the instruction it names
    cursor = rows[static_cast<size_t>(line)].address;
    // The marks column toggles a breakpoint
    if (event->position().x() < characterWidth() * disassembly_view::MARK_CHARACTERS) toggleBreakpointAtCursor();
    viewport()->update();
}

void DisassemblyView::wheelEvent(QWheelEvent *event)
{
    const int steps = event->angleDelta().y() / QWheelEvent::DefaultDeltasPerStep;
    scrollLines(-steps * disassembly_view::WHEEL_LINES);
    event->accept();
}

// The scroll bar moved: it is the address at the top
void DisassemblyView::scrollContentsBy(int, int)
{
    top = static_cast<uint16_t>(verticalScrollBar()->value());
    viewport()->update();
}
