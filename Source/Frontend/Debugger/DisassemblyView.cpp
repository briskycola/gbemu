#include "Frontend/Debugger/DisassemblyView.hpp"
#include "Core/Emulator.hpp"
#include "Debugger/Debugger.hpp"
#include "Debugger/Disassembler.hpp"
#include "Frontend/Debugger/Hex.hpp"
#include <QFontDatabase>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QWheelEvent>
#include <algorithm>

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

std::vector<uint16_t> DisassemblyView::visibleAddresses() const
{
    std::vector<uint16_t> addresses;
    if (!emulator) return addresses;
    uint16_t address = top;
    for (int row = 0; row < visibleRows(); row++)
    {
        addresses.push_back(address);
        address = nextAddress(address);
    }
    return addresses;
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
    std::vector<uint16_t> addresses = visibleAddresses();
    std::vector<uint16_t>::const_iterator cursorEntry = std::find(addresses.begin(), addresses.end(), cursor);
    int row = cursorEntry == addresses.end() ? 0 : static_cast<int>(cursorEntry - addresses.begin());
    if (cursorEntry == addresses.end()) cursor = top;

    for (int step = 0; step < lines; step++)
    {
        cursor = nextAddress(cursor);
        if (++row >= visibleRows())
        {
            top = nextAddress(top);
            row--;
        }
    }
    for (int step = 0; step > lines; step--)
    {
        if (row == 0)
        {
            top = previousAddress(top);
            cursor = top;
        }
        else
        {
            row--;
            addresses = visibleAddresses();
            cursor = addresses[static_cast<size_t>(row)];
        }
    }
    scrollTo(top);
}

// What part of the memory map an address is in
// https://gbdev.io/pandocs/Memory_Map.html
QString DisassemblyView::regionName(uint16_t address)
{
    if (address < 0x4000) return QStringLiteral("ROM0");
    if (address < 0x8000) return QStringLiteral("ROMX");
    if (address < 0xA000) return QStringLiteral("VRAM");
    if (address < 0xC000) return QStringLiteral("SRAM");
    if (address < 0xE000) return QStringLiteral("WRAM");
    if (address < 0xFE00) return QStringLiteral("ECHO");
    if (address < 0xFEA0) return QStringLiteral("OAM ");
    if (address < 0xFF00) return QStringLiteral("----");
    if (address < 0xFF80) return QStringLiteral("I/O ");
    if (address < 0xFFFF) return QStringLiteral("HRAM");
    return QStringLiteral("IE  ");
}

void DisassemblyView::showPC(uint16_t address)
{
    pc = address;
    showsPC = true;
    cursor = address;
    const std::vector<uint16_t> addresses = visibleAddresses();
    if (std::find(addresses.begin(), addresses.end(), address) != addresses.end())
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
    const QString text = QInputDialog::getText(this, tr("Go To"), tr("Address (hex):"), QLineEdit::Normal,
                                               hex::word(cursor), &accepted);
    uint16_t address = 0;
    if (accepted && hex::parseWord(text, address)) goTo(address);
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

    uint16_t address = top;
    // One more row than fits, cut off at the bottom
    for (int row = 0; row <= visibleRows(); row++)
    {
        const Instruction instruction = debugger.disassemble(address);
        const QRect line(0, row * height, viewport()->width(), height);
        const bool isCursor = address == cursor && hasFocus();
        const bool isPC = showsPC && address == pc;
        const bool isBreakpoint = debugger.hasBreakpoint(address);

        if (isCursor) painter.fillRect(line, highlight);
        else if (isPC) painter.fillRect(line, pcBackground);
        else if (isBreakpoint) painter.fillRect(line, breakpointBackground);
        if (address == cursor && !hasFocus())
        {
            painter.setPen(QPen(highlight, 1, Qt::DotLine));
            painter.drawRect(line.adjusted(0, 0, -1, -1));
        }

        if (isBreakpoint)
        {
            painter.setPen(Qt::NoPen);
            painter.setBrush(breakpointMark);
            const int size = std::min(height * 2 / 3, width * 5 / 4);
            painter.drawEllipse(QRect(width / 4, line.top() + (height - size) / 2, size, size));
            painter.setBrush(Qt::NoBrush);
        }

        const QColor textColor = palette().color(isCursor ? QPalette::HighlightedText : QPalette::Text);
        if (isPC)
        {
            // An arrow pointing at the instruction
            const int arrowTop = line.top() + height / 5;
            const int arrowBottom = line.bottom() - height / 5;
            const QPoint arrow[3] =
            {
                QPoint(width * 3 / 2, arrowTop),
                QPoint(width * 3 / 2, arrowBottom),
                QPoint(width * 5 / 2, (arrowTop + arrowBottom) / 2),
            };
            painter.setPen(Qt::NoPen);
            painter.setBrush(textColor);
            painter.drawPolygon(arrow, 3);
            painter.setBrush(Qt::NoBrush);
        }
        painter.setPen(textColor);

        QString bytes;
        for (uint8_t byteIndex = 0; byteIndex < instruction.length; byteIndex++) bytes += hex::byte(instruction.bytes[byteIndex]) + QLatin1Char(' ');
        int textX = width * disassembly_view::MARK_CHARACTERS;
        painter.drawText(QRect(textX, line.top(), viewport()->width(), height), Qt::AlignVCenter,
                         regionName(address) + QLatin1Char(':') + hex::word(address));
        textX += width * disassembly_view::ADDRESS_CHARACTERS;
        painter.drawText(QRect(textX, line.top(), viewport()->width(), height), Qt::AlignVCenter, bytes);
        textX += width * disassembly_view::BYTES_CHARACTERS;
        painter.drawText(QRect(textX, line.top(), viewport()->width(), height), Qt::AlignVCenter,
                         QString::fromStdString(instruction.text));

        address = static_cast<uint16_t>(address + instruction.length);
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
    const std::vector<uint16_t> addresses = visibleAddresses();
    const int row = static_cast<int>(event->position().y()) / lineHeight();
    if (row < 0 || row >= static_cast<int>(addresses.size())) return;
    cursor = addresses[static_cast<size_t>(row)];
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
