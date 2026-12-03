#pragma once

#include "Debugger/Debugger.hpp"
#include <QDialog>
#include <cstdint>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;

// Adds or changes a breakpoint or watchpoint: what it watches for (running
// an instruction, or reading or writing memory), where, in which bank, and
// on what condition. Addresses can be hex or labels.
class BreakpointDialog final : public QDialog
{
    private:
        // The kinds, in the order the list shows them
        enum Kind { EXECUTE, READ, WRITE, READ_OR_WRITE };

        const Debugger &debugger;
        QComboBox *kind;
        QLineEdit *start;
        QLabel *endLabel;
        QLineEdit *end;
        QCheckBox *onlyInBank;
        QLineEdit *bank;
        QLineEdit *condition;
        QLabel *problem;

        Breakpoint editedBreakpoint;
        Watchpoint editedWatchpoint;

        void kindChanged();
        // Offers the bank at the address typed, for a new breakpoint
        void offerBank();
        bool readBank(int32_t &value) const;

    public:
        explicit BreakpointDialog(const Debugger &debugger, QWidget *parent = nullptr);

        // What the dialog starts with: a new breakpoint at an address, or one to change
        void startWith(uint16_t address);
        void startWith(const Breakpoint &breakpoint);
        void startWith(const Watchpoint &watchpoint);

        // What was chosen, once accepted
        bool isWatchpoint() const;
        const Breakpoint &breakpoint() const { return editedBreakpoint; }
        const Watchpoint &watchpoint() const { return editedWatchpoint; }

        // Checks what was typed, and says what is wrong if anything is
        void accept() override;
};
