#pragma once

#include "Core/Debug/DebugHooks.hpp"
#include <QWidget>
#include <array>
#include <cstdint>
#include "Frontend/Debugger/DebuggerViewListener.hpp"
#include <utility>

class Emulator;
class QCheckBox;
class QLabel;
class QLineEdit;

namespace registers_view
{
    // The register pairs, in the order they are shown
    static constexpr int AF = 0, BC = 1, DE = 2, HL = 3, SP = 4, PC = 5;
    static constexpr int WORD_COUNT = 6;
    // Z, N, H and C: bits 7 to 4 of F
    static constexpr int FLAG_COUNT = 4;
    static constexpr int FIRST_FLAG_BIT = 7;

    // I/O registers worth seeing at a glance
    // https://gbdev.io/pandocs/Hardware_Reg_List.html
    static constexpr int IO_COUNT = 5;
    static constexpr std::array<uint16_t, IO_COUNT> IO_ADDRESSES = {0xFF40, 0xFF41, 0xFF44, 0xFFFF, 0xFF0F};
    static constexpr std::array<const char *, IO_COUNT> IO_NAMES = {"LCDC", "STAT", "LY", "IE", "IF"};
}

// The registers pane: the CPU's register pairs, flags and IME, which can be
// changed while paused, and a few I/O registers
// https://gbdev.io/pandocs/CPU_Registers_and_Flags.html
class RegistersView final : public QWidget
{
    private:
        Emulator *emulator = nullptr;
        std::array<QLineEdit *, registers_view::WORD_COUNT> words{};
        std::array<QCheckBox *, registers_view::FLAG_COUNT> flags{};
        QCheckBox *ime;
        QLabel *cpuMode;
        std::array<QLabel *, registers_view::IO_COUNT> ioLabels{};
        DebuggerViewListener *listener = nullptr;

        // What the user typed or ticked, into the CPU
        void applyWords();
        void applyFlags();
        void apply(const CPUState &state);

    public:
        explicit RegistersView(QWidget *parent = nullptr);

        void setEmulator(Emulator *newEmulator);
        // Shows the registers as they are now
        void refresh();
        // Registers can be changed only while the CPU is paused
        void setEditable(bool editable);

        // Called after a register is changed
        // Who is told when the user changes a register
        void setListener(DebuggerViewListener *newListener) { listener = newListener; }
};
