#include "Frontend/Debugger/RegistersView.hpp"
#include "Core/Emulator.hpp"
#include "Frontend/Debugger/Hex.hpp"
#include <QCheckBox>
#include <QFontDatabase>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>

RegistersView::RegistersView(QWidget *parent) : QWidget(parent)
{
    const QFont fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    static const std::array<const char *, registers_view::WORD_COUNT> WORD_NAMES = {"AF", "BC", "DE", "HL", "SP", "PC"};
    static const std::array<const char *, registers_view::FLAG_COUNT> FLAG_NAMES = {"Z", "N", "H", "C"};

    QGridLayout *wordGrid = new QGridLayout;
    for (int i = 0; i < registers_view::WORD_COUNT; i++)
    {
        QLabel *label = new QLabel(QString::fromLatin1(WORD_NAMES[i]));
        label->setFont(fixed);
        words[i] = new QLineEdit;
        words[i]->setFont(fixed);
        words[i]->setInputMask(QStringLiteral(">HHHH"));
        words[i]->setMaximumWidth(words[i]->fontMetrics().horizontalAdvance(QStringLiteral("00000000")));
        connect(words[i], &QLineEdit::editingFinished, this, &RegistersView::applyWords);
        wordGrid->addWidget(label, i / 2, (i % 2) * 2);
        wordGrid->addWidget(words[i], i / 2, (i % 2) * 2 + 1);
    }

    QHBoxLayout *flagRow = new QHBoxLayout;
    for (int i = 0; i < registers_view::FLAG_COUNT; i++)
    {
        flags[i] = new QCheckBox(QString::fromLatin1(FLAG_NAMES[i]));
        connect(flags[i], &QCheckBox::clicked, this, &RegistersView::applyFlags);
        flagRow->addWidget(flags[i]);
    }
    flagRow->addStretch();

    ime = new QCheckBox(tr("IME"));
    ime->setToolTip(tr("Interrupt master enable"));
    connect(ime, &QCheckBox::clicked, this, &RegistersView::applyFlags);
    cpuMode = new QLabel;
    QHBoxLayout *imeRow = new QHBoxLayout;
    imeRow->addWidget(ime);
    imeRow->addWidget(cpuMode);
    imeRow->addStretch();

    QGridLayout *ioGrid = new QGridLayout;
    for (int i = 0; i < registers_view::IO_COUNT; i++)
    {
        QLabel *name = new QLabel(QString::fromLatin1(registers_view::IO_NAMES[i]));
        name->setFont(fixed);
        io[i] = new QLabel;
        io[i]->setFont(fixed);
        io[i]->setTextInteractionFlags(Qt::TextSelectableByMouse);
        ioGrid->addWidget(name, i / 2, (i % 2) * 2);
        ioGrid->addWidget(io[i], i / 2, (i % 2) * 2 + 1);
    }

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addLayout(wordGrid);
    layout->addLayout(flagRow);
    layout->addLayout(imeRow);
    layout->addSpacing(fontMetrics().height() / 2);
    layout->addLayout(ioGrid);
    layout->addStretch();

    setEmulator(nullptr);
}

void RegistersView::setEmulator(Emulator *newEmulator)
{
    emulator = newEmulator;
    refresh();
}

void RegistersView::setEditable(bool editable)
{
    const bool enabled = editable && emulator;
    for (QLineEdit *word : words) word->setReadOnly(!enabled);
    for (QCheckBox *flag : flags) flag->setEnabled(enabled);
    ime->setEnabled(enabled);
}

void RegistersView::refresh()
{
    if (!emulator)
    {
        for (QLineEdit *word : words) word->clear();
        for (QCheckBox *flag : flags) flag->setChecked(false);
        ime->setChecked(false);
        cpuMode->clear();
        for (QLabel *value : io) value->clear();
        setEditable(false);
        return;
    }

    const CPUState state = emulator->getCPUState();
    const std::array<uint16_t, registers_view::WORD_COUNT> values =
    {
        static_cast<uint16_t>(state.a << 8 | state.f), static_cast<uint16_t>(state.b << 8 | state.c),
        static_cast<uint16_t>(state.d << 8 | state.e), static_cast<uint16_t>(state.h << 8 | state.l),
        state.sp, state.pc,
    };
    for (int i = 0; i < registers_view::WORD_COUNT; i++)
    {
        // Don't overwrite what the user is typing
        if (words[i]->hasFocus() && words[i]->isModified()) continue;
        words[i]->setText(hex::word(values[i]));
        words[i]->setModified(false);
    }
    for (int i = 0; i < registers_view::FLAG_COUNT; i++)
        flags[i]->setChecked((state.f >> (registers_view::FIRST_FLAG_BIT - i)) & 1);
    ime->setChecked(state.ime);
    cpuMode->setText(state.stopped ? tr("STOP") : state.halted ? tr("HALT") : QString());
    for (int i = 0; i < registers_view::IO_COUNT; i++)
        io[i]->setText(hex::byte(emulator->peek(registers_view::IO_ADDRESSES[i])));
}

void RegistersView::applyWords()
{
    if (!emulator || words[0]->isReadOnly()) return;
    std::array<uint16_t, registers_view::WORD_COUNT> values{};
    for (int i = 0; i < registers_view::WORD_COUNT; i++)
    {
        // A half-typed value is left as it was
        if (!words[i]->hasAcceptableInput() || !hex::parseWord(words[i]->text(), values[i]))
        {
            refresh();
            return;
        }
    }
    CPUState state = emulator->getCPUState();
    state.a = static_cast<uint8_t>(values[registers_view::AF] >> 8);
    state.f = static_cast<uint8_t>(values[registers_view::AF]);
    state.b = static_cast<uint8_t>(values[registers_view::BC] >> 8);
    state.c = static_cast<uint8_t>(values[registers_view::BC]);
    state.d = static_cast<uint8_t>(values[registers_view::DE] >> 8);
    state.e = static_cast<uint8_t>(values[registers_view::DE]);
    state.h = static_cast<uint8_t>(values[registers_view::HL] >> 8);
    state.l = static_cast<uint8_t>(values[registers_view::HL]);
    state.sp = values[registers_view::SP];
    state.pc = values[registers_view::PC];
    apply(state);
}

void RegistersView::applyFlags()
{
    if (!emulator) return;
    CPUState state = emulator->getCPUState();
    uint8_t f = 0;
    for (int i = 0; i < registers_view::FLAG_COUNT; i++)
        if (flags[i]->isChecked()) f = static_cast<uint8_t>(f | 1 << (registers_view::FIRST_FLAG_BIT - i));
    state.f = f;
    state.ime = ime->isChecked();
    apply(state);
}

void RegistersView::apply(const CPUState &state)
{
    const CPUState before = emulator->getCPUState();
    const bool changed = state.a != before.a || state.f != before.f || state.b != before.b || state.c != before.c ||
                         state.d != before.d || state.e != before.e || state.h != before.h || state.l != before.l ||
                         state.sp != before.sp || state.pc != before.pc || state.ime != before.ime;
    if (!changed) return;
    emulator->setCPUState(state);
    for (QLineEdit *word : words) word->setModified(false);
    refresh();
    if (onEdited) onEdited();
}
