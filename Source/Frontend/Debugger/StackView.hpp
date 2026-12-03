#pragma once

#include <QListWidget>
#include <cstdint>
#include "Frontend/Debugger/DebuggerViewListener.hpp"
#include <utility>

class Emulator;

namespace stack_view
{
    // How many 16-bit entries from SP up are shown
    static constexpr int ENTRIES = 32;
}

// The stack pane: the 16-bit values from SP up, which hold return addresses
// and pushed registers. Double-clicking one shows that address in the
// disassembly.
class StackView final : public QListWidget
{
    private:
        Emulator *emulator = nullptr;
        DebuggerViewListener *listener = nullptr;

        // Double-clicked: shows the code the entry points to
        void entryActivated(QListWidgetItem *entryItem);

    public:
        explicit StackView(QWidget *parent = nullptr);

        void setEmulator(Emulator *newEmulator);
        void refresh();

        // Who is told to show an entry's code
        void setListener(DebuggerViewListener *newListener) { listener = newListener; }
};
