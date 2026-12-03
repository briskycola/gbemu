#include "Frontend/Debugger/StackView.hpp"
#include "Core/Emulator.hpp"
#include "Frontend/Debugger/Hex.hpp"
#include <QFontDatabase>

StackView::StackView(QWidget *parent) : QListWidget(parent)
{
    setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    setSelectionMode(QAbstractItemView::SingleSelection);
    connect(this, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item)
        {
            if (onActivated) onActivated(static_cast<uint16_t>(item->data(Qt::UserRole).toUInt()));
        });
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
    for (int i = 0; i < stack_view::ENTRIES; i++)
    {
        const int address = sp + i * 2;
        if (address + 1 > 0xFFFF) break;
        const uint16_t value = static_cast<uint16_t>(emulator->peek(static_cast<uint16_t>(address)) |
                                                     emulator->peek(static_cast<uint16_t>(address + 1)) << 8);
        QListWidgetItem *item = new QListWidgetItem(hex::word(static_cast<uint16_t>(address)) +
                                                    QStringLiteral("  ") + hex::word(value), this);
        item->setData(Qt::UserRole, value);
        if (i == 0)
        {
            QFont bold = font();
            bold.setBold(true);
            item->setFont(bold);
            item->setToolTip(tr("SP"));
        }
    }
    if (selected >= 0 && selected < count()) setCurrentRow(selected);
}
