#pragma once

#include <QListWidget>
#include <cstdint>
#include <functional>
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
        std::function<void(uint16_t)> onActivated;

    public:
        explicit StackView(QWidget *parent = nullptr);

        void setEmulator(Emulator *newEmulator);
        void refresh();

        void setOnActivated(std::function<void(uint16_t)> callback) { onActivated = std::move(callback); }
};
