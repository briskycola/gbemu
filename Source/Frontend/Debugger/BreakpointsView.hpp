#pragma once

#include <QWidget>
#include <cstdint>
#include <functional>
#include <utility>

namespace breakpoints_view
{
    // What a row of the list is
    static constexpr int IS_WATCHPOINT_ROLE = Qt::UserRole;
    static constexpr int INDEX_ROLE         = Qt::UserRole + 1;
    static constexpr int ADDRESS_ROLE       = Qt::UserRole + 2;

    enum Column { KIND_COLUMN, PLACE_COLUMN, CONDITION_COLUMN, COLUMN_COUNT };
}

class Debugger;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

// The breakpoints pane: every breakpoint and watchpoint, with a box to
// enable or disable each, and buttons to add, change and remove them.
// Double-clicking one shows its address, in the disassembly or memory.
class BreakpointsView final : public QWidget
{
    private:
        Debugger &debugger;
        QTreeWidget *list;
        QPushButton *editButton;
        QPushButton *removeButton;
        std::function<void()> onChanged;
        std::function<void(uint16_t)> onShowCode;
        std::function<void(uint16_t)> onShowMemory;
        // Where to start a new breakpoint
        std::function<uint16_t()> suggestedAddress;

        void add();
        void editSelected();
        void removeSelected();
        void itemChanged(QTreeWidgetItem *item);
        void changed();

    public:
        explicit BreakpointsView(Debugger &debugger, QWidget *parent = nullptr);

        // Lists the breakpoints and watchpoints as they are now
        void refresh();

        // Called after a breakpoint or watchpoint is added, changed or removed
        void setOnChanged(std::function<void()> callback) { onChanged = std::move(callback); }
        void setOnShowCode(std::function<void(uint16_t)> callback) { onShowCode = std::move(callback); }
        void setOnShowMemory(std::function<void(uint16_t)> callback) { onShowMemory = std::move(callback); }
        void setSuggestedAddress(std::function<uint16_t()> callback) { suggestedAddress = std::move(callback); }
};
