#pragma once

#include <QAbstractScrollArea>
#include <cstdint>
#include "Frontend/Debugger/DebuggerViewListener.hpp"
#include <utility>
#include <vector>

class Debugger;
class Emulator;

namespace disassembly_view
{
    // Columns, in characters: breakpoint and PC marks, "ROM0:0150 ", the bytes
    static constexpr int MARK_CHARACTERS    = 3;
    static constexpr int ADDRESS_CHARACTERS = 11;
    static constexpr int BYTES_CHARACTERS   = 10;

    // Following PC shows a few instructions before it
    static constexpr int LINES_BEFORE_PC = 4;
    // To find the instruction before an address, decoding starts up to this
    // many bytes back
    static constexpr int SYNC_BYTES  = 24;
    static constexpr int WHEEL_LINES = 3;
}

// The disassembly pane: instructions from an address on, with breakpoints
// (a red dot), where PC is (an arrow) and a cursor. Clicking the left edge
// toggles a breakpoint. The scroll bar covers the whole address space.
//
// Machine code has instructions of different lengths, so scrolling up has to
// guess where the previous instruction starts. Like other debuggers, this
// decodes from a little earlier and keeps the guess that lands on the
// current instruction.
class DisassemblyView final : public QAbstractScrollArea
{
    private:
        Debugger &debugger;
        Emulator *emulator = nullptr;
        uint16_t top = 0;
        uint16_t cursor = 0;
        uint16_t pc = 0;
        bool showsPC = false;
        DebuggerViewListener *listener = nullptr;

        int lineHeight() const;
        int characterWidth() const;
        int visibleRows() const;
        // The addresses of the instructions on screen, from the top
        std::vector<uint16_t> visibleAddresses() const;
        uint16_t nextAddress(uint16_t address) const;
        uint16_t previousAddress(uint16_t address) const;
        void scrollTo(uint16_t newTop);
        void scrollLines(int lines);
        void moveCursor(int lines);
        static QString regionName(uint16_t address);

    protected:
        void paintEvent(QPaintEvent *event) override;
        void keyPressEvent(QKeyEvent *event) override;
        void mousePressEvent(QMouseEvent *event) override;
        void wheelEvent(QWheelEvent *event) override;
        void scrollContentsBy(int horizontalChange, int verticalChange) override;

    public:
        explicit DisassemblyView(Debugger &debugger, QWidget *parent = nullptr);

        void setEmulator(Emulator *newEmulator);
        // Marks where PC is, and scrolls to it if it is off screen
        void showPC(uint16_t address);
        void hidePC();
        // Shows an address at the top, with the cursor on it
        void goTo(uint16_t address);
        // Asks for an address to go to
        void askGoTo();
        uint16_t cursorAddress() const { return cursor; }
        void toggleBreakpointAtCursor();

        // Who is told when a breakpoint is toggled here
        void setListener(DebuggerViewListener *newListener) { listener = newListener; }
};
