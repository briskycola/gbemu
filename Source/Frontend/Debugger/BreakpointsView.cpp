#include "Frontend/Debugger/BreakpointsView.hpp"
#include "Debugger/Debugger.hpp"
#include "Frontend/Debugger/BreakpointDialog.hpp"
#include "Frontend/Debugger/Places.hpp"
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QVBoxLayout>

BreakpointsView::BreakpointsView(Debugger &debugger, QWidget *parent) :
    QWidget(parent),
    debugger(debugger)
{
    breakpointList = new QTreeWidget;
    breakpointList->setColumnCount(breakpoints_view::COLUMN_COUNT);
    breakpointList->setHeaderLabels({tr("Pause on"), tr("Where"), tr("Condition")});
    breakpointList->setRootIsDecorated(false);
    breakpointList->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    breakpointList->header()->setStretchLastSection(true);
    connect(breakpointList, &QTreeWidget::itemChanged, this, &BreakpointsView::itemChanged);
    connect(breakpointList, &QTreeWidget::itemSelectionChanged, this, &BreakpointsView::selectionChanged);
    connect(breakpointList, &QTreeWidget::itemDoubleClicked, this, &BreakpointsView::itemActivated);

    QPushButton *addButton = new QPushButton(tr("Add…"));
    connect(addButton, &QPushButton::clicked, this, &BreakpointsView::add);
    editButton = new QPushButton(tr("Change…"));
    connect(editButton, &QPushButton::clicked, this, &BreakpointsView::editSelected);
    removeButton = new QPushButton(tr("Remove"));
    connect(removeButton, &QPushButton::clicked, this, &BreakpointsView::removeSelected);
    editButton->setEnabled(false);
    removeButton->setEnabled(false);

    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->addWidget(addButton);
    buttons->addWidget(editButton);
    buttons->addWidget(removeButton);
    buttons->addStretch();

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(breakpointList, 1);
    layout->addLayout(buttons);
}

void BreakpointsView::refresh()
{
    const QSignalBlocker blocker(breakpointList);
    const int selected = breakpointList->indexOfTopLevelItem(breakpointList->currentItem());
    breakpointList->clear();

    const std::vector<Breakpoint> &breakpoints = debugger.getBreakpoints();
    for (size_t breakpointIndex = 0; breakpointIndex < breakpoints.size(); breakpointIndex++)
    {
        const Breakpoint &breakpoint = breakpoints[breakpointIndex];
        QString place = places::name(breakpoint.address, breakpoint.bank);
        if (breakpoint.bank == debugger::ANY_BANK && places::isBanked(breakpoint.address)) place += tr(" (any bank)");
        if (breakpoint.bank >= 0)
        {
            const std::string label = debugger.getSymbols().labelAt(static_cast<uint32_t>(breakpoint.bank), breakpoint.address);
            if (!label.empty()) place += QStringLiteral(" %1").arg(QString::fromStdString(label));
        }
        QTreeWidgetItem *breakpointItem = new QTreeWidgetItem(breakpointList, {tr("Run"), place, QString::fromStdString(breakpoint.condition.text())});
        breakpointItem->setCheckState(breakpoints_view::KIND_COLUMN, breakpoint.enabled ? Qt::Checked : Qt::Unchecked);
        breakpointItem->setData(breakpoints_view::KIND_COLUMN, breakpoints_view::IS_WATCHPOINT_ROLE, false);
        breakpointItem->setData(breakpoints_view::KIND_COLUMN, breakpoints_view::INDEX_ROLE, static_cast<uint>(breakpointIndex));
        breakpointItem->setData(breakpoints_view::KIND_COLUMN, breakpoints_view::ADDRESS_ROLE, breakpoint.address);
    }

    const std::vector<Watchpoint> &watchpoints = debugger.getWatchpoints();
    for (size_t watchpointIndex = 0; watchpointIndex < watchpoints.size(); watchpointIndex++)
    {
        const Watchpoint &watchpoint = watchpoints[watchpointIndex];
        static const char *const KINDS[] = {"Read", "Write", "Read/write"};
        QString place = hex::word(watchpoint.start);
        if (watchpoint.end != watchpoint.start) place += QStringLiteral("-") + hex::word(watchpoint.end);
        const std::string label = debugger.labelAt(watchpoint.start);
        if (!label.empty()) place += QStringLiteral(" %1").arg(QString::fromStdString(label));
        QTreeWidgetItem *watchpointItem = new QTreeWidgetItem(breakpointList, {tr(KINDS[static_cast<int>(watchpoint.kind)]), place,
                                                           QString::fromStdString(watchpoint.condition.text())});
        watchpointItem->setCheckState(breakpoints_view::KIND_COLUMN, watchpoint.enabled ? Qt::Checked : Qt::Unchecked);
        watchpointItem->setData(breakpoints_view::KIND_COLUMN, breakpoints_view::IS_WATCHPOINT_ROLE, true);
        watchpointItem->setData(breakpoints_view::KIND_COLUMN, breakpoints_view::INDEX_ROLE, static_cast<uint>(watchpointIndex));
        watchpointItem->setData(breakpoints_view::KIND_COLUMN, breakpoints_view::ADDRESS_ROLE, watchpoint.start);
    }

    // Wide enough for what they hold, but they can still be resized
    breakpointList->resizeColumnToContents(breakpoints_view::KIND_COLUMN);
    breakpointList->resizeColumnToContents(breakpoints_view::PLACE_COLUMN);
    if (selected >= 0 && selected < breakpointList->topLevelItemCount()) breakpointList->setCurrentItem(breakpointList->topLevelItem(selected));
    const bool hasSelection = breakpointList->currentItem() != nullptr;
    editButton->setEnabled(hasSelection);
    removeButton->setEnabled(hasSelection);
}

void BreakpointsView::changed()
{
    refresh();
    if (listener) listener->breakpointsChanged();
}

void BreakpointsView::add()
{
    BreakpointDialog dialog(debugger, this);
    dialog.startWith(listener ? listener->suggestedBreakpointAddress() : static_cast<uint16_t>(0));
    if (dialog.exec() != QDialog::Accepted) return;
    if (dialog.isWatchpoint()) debugger.addWatchpoint(dialog.watchpoint());
    else debugger.addBreakpoint(dialog.breakpoint());
    changed();
}

void BreakpointsView::editSelected()
{
    QTreeWidgetItem *selectedItem = breakpointList->currentItem();
    if (!selectedItem) return;
    const bool wasWatchpoint = selectedItem->data(breakpoints_view::KIND_COLUMN, breakpoints_view::IS_WATCHPOINT_ROLE).toBool();
    const size_t index = selectedItem->data(breakpoints_view::KIND_COLUMN, breakpoints_view::INDEX_ROLE).toUInt();

    BreakpointDialog dialog(debugger, this);
    if (wasWatchpoint) dialog.startWith(debugger.getWatchpoints().at(index));
    else dialog.startWith(debugger.getBreakpoints().at(index));
    if (dialog.exec() != QDialog::Accepted) return;

    // Changing a breakpoint into a watchpoint, or back, moves it to the other list
    if (dialog.isWatchpoint() == wasWatchpoint)
    {
        if (wasWatchpoint) debugger.setWatchpoint(index, dialog.watchpoint());
        else debugger.setBreakpoint(index, dialog.breakpoint());
    }
    else
    {
        if (wasWatchpoint) debugger.removeWatchpointAt(index);
        else debugger.removeBreakpointAt(index);
        if (dialog.isWatchpoint()) debugger.addWatchpoint(dialog.watchpoint());
        else debugger.addBreakpoint(dialog.breakpoint());
    }
    changed();
}

void BreakpointsView::removeSelected()
{
    QTreeWidgetItem *selectedItem = breakpointList->currentItem();
    if (!selectedItem) return;
    const size_t index = selectedItem->data(breakpoints_view::KIND_COLUMN, breakpoints_view::INDEX_ROLE).toUInt();
    if (selectedItem->data(breakpoints_view::KIND_COLUMN, breakpoints_view::IS_WATCHPOINT_ROLE).toBool()) debugger.removeWatchpointAt(index);
    else debugger.removeBreakpointAt(index);
    changed();
}

// The box next to one was ticked or cleared
void BreakpointsView::itemChanged(QTreeWidgetItem *changedItem)
{
    const bool enabled = changedItem->checkState(breakpoints_view::KIND_COLUMN) == Qt::Checked;
    const size_t index = changedItem->data(breakpoints_view::KIND_COLUMN, breakpoints_view::INDEX_ROLE).toUInt();
    if (changedItem->data(breakpoints_view::KIND_COLUMN, breakpoints_view::IS_WATCHPOINT_ROLE).toBool())
    {
        Watchpoint watchpoint = debugger.getWatchpoints().at(index);
        if (watchpoint.enabled == enabled) return;
        watchpoint.enabled = enabled;
        debugger.setWatchpoint(index, watchpoint);
    }
    else
    {
        Breakpoint breakpoint = debugger.getBreakpoints().at(index);
        if (breakpoint.enabled == enabled) return;
        breakpoint.enabled = enabled;
        debugger.setBreakpoint(index, breakpoint);
    }
    changed();
}

void BreakpointsView::selectionChanged()
{
    const bool selected = breakpointList->currentItem() != nullptr;
    editButton->setEnabled(selected);
    removeButton->setEnabled(selected);
}

void BreakpointsView::itemActivated(QTreeWidgetItem *activatedItem)
{
    if (!listener) return;
    const uint16_t address = static_cast<uint16_t>(
        activatedItem->data(breakpoints_view::KIND_COLUMN, breakpoints_view::ADDRESS_ROLE).toUInt());
    const bool watchpoint = activatedItem->data(breakpoints_view::KIND_COLUMN, breakpoints_view::IS_WATCHPOINT_ROLE).toBool();
    if (watchpoint) listener->showMemory(address);
    else listener->showCode(address);
}
