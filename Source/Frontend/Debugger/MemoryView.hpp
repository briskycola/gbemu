#pragma once

#include <QAbstractScrollArea>
#include <cstdint>
#include "Frontend/Debugger/DebuggerViewListener.hpp"
#include <utility>

class Debugger;
class Emulator;

namespace memory_view
{
    static constexpr int BYTES_PER_ROW = 16;
    static constexpr int ROWS          = 0x10000 / BYTES_PER_ROW;
    // Columns, in characters: "C000  ", then each byte takes 3, with one
    // more between the two halves of a row, then the bytes as text
    static constexpr int ADDRESS_CHARACTERS = 6;
    static constexpr int BYTE_CHARACTERS    = 3;
    static constexpr int TEXT_GAP           = 2;
    static constexpr int WHEEL_ROWS         = 3;
}

// The memory pane: all 64 KiB as hex and text, as the CPU sees it (through
// Emulator::peek(), so even VRAM and OAM while the PPU has them). Typing two
// hex digits writes the byte at the cursor (through Emulator::poke(), which
// has the write's effects, like switching a ROM bank).
class MemoryView final : public QAbstractScrollArea
{
    private:
        const Debugger &debugger;
        Emulator *emulator = nullptr;
        uint16_t cursor = 0xC000;
        // The first hex digit of a byte being typed
        bool typedHighNibble = false;
        uint8_t highNibble = 0;
        DebuggerViewListener *listener = nullptr;

        int lineHeight() const;
        int characterWidth() const;
        int visibleRows() const;
        int firstRow() const;
        // Where byte i of a row starts, and where the row's text starts, in characters
        static int byteColumn(int byteIndex);
        static int textColumn();
        void moveCursor(int bytes);
        void ensureCursorVisible();
        void typeDigit(uint8_t digit);

    protected:
        void paintEvent(QPaintEvent *event) override;
        void keyPressEvent(QKeyEvent *event) override;
        void mousePressEvent(QMouseEvent *event) override;
        void wheelEvent(QWheelEvent *event) override;
        void resizeEvent(QResizeEvent *event) override;
        void scrollContentsBy(int horizontalChange, int verticalChange) override;

    public:
        explicit MemoryView(const Debugger &debugger, QWidget *parent = nullptr);

        void setEmulator(Emulator *newEmulator);
        void goTo(uint16_t address);
        // Asks for an address or label to go to
        void askGoTo();
        void refresh();

        // Called after a byte is written
        // Who is told when the user changes a byte
        void setListener(DebuggerViewListener *newListener) { listener = newListener; }
};
