#include "Frontend/Debugger/StackView.hpp"
#include "Core/Emulator.hpp"
#include "Frontend/Debugger/Hex.hpp"
#include <QFontDatabase>

StackView::StackView(QWidget *parent) : QListWidget(parent)
{
    setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    setSelectionMode(QAbstractItemView::SingleSelection);
    connect(this, &QListWidget::itemDoubleClicked, this, &StackView::entryActivated);
}

void StackView::entryActivated(QListWidgetItem *entryItem)
{
    if (listener) listener->showCode(static_cast<uint16_t>(entryItem->data(Qt::UserRole).toUInt()));
}

void StackView::setEmulator(Emulator *newEmulator)
{
    emulator = newEmulator;
    refresh();
}

void StackView::refresh()
{
    const int selected = currentRow();
    clear();
    if (!emulator) return;

    const uint16_t sp = emulator->getCPUState().sp;
    for (int entryIndex = 0; entryIndex < stack_view::ENTRIES; entryIndex++)
    {
        const int address = sp + entryIndex * 2;
        if (address + 1 > 0xFFFF) break;
        const uint16_t value = static_cast<uint16_t>(emulator->peek(static_cast<uint16_t>(address)) |
                                                     emulator->peek(static_cast<uint16_t>(address + 1)) << 8);
        QListWidgetItem *entryItem = new QListWidgetItem(hex::word(static_cast<uint16_t>(address)) +
                                                    QStringLiteral("  ") + hex::word(value), this);
        entryItem->setData(Qt::UserRole, value);
        if (entryIndex == 0)
        {
            QFont bold = font();
            bold.setBold(true);
            entryItem->setFont(bold);
            entryItem->setToolTip(tr("SP"));
        }
    }
    if (selected >= 0 && selected < count()) setCurrentRow(selected);
}
