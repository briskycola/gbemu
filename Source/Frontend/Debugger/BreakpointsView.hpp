#pragma once

#include <QWidget>
#include <cstdint>
#include "Frontend/Debugger/DebuggerViewListener.hpp"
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
        QTreeWidget *breakpointList;
        QPushButton *editButton;
        QPushButton *removeButton;
        DebuggerViewListener *listener = nullptr;

        void add();
        void editSelected();
        void removeSelected();
        void itemChanged(QTreeWidgetItem *changedItem);
        void changed();
        // A breakpoint is selected, or none is
        void selectionChanged();
        // Double-clicked: shows where the breakpoint or watchpoint is
        void itemActivated(QTreeWidgetItem *activatedItem);

    public:
        explicit BreakpointsView(Debugger &debugger, QWidget *parent = nullptr);

        // Lists the breakpoints and watchpoints as they are now
        void refresh();

        // Who is told when a breakpoint or watchpoint is added, changed or
        // removed, is asked to show an address, and suggests where a new
        // breakpoint starts
        void setListener(DebuggerViewListener *newListener) { listener = newListener; }
};
