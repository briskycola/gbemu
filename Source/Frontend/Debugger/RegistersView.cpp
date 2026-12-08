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
    for (int wordIndex = 0; wordIndex < registers_view::WORD_COUNT; wordIndex++)
    {
        QLabel *label = new QLabel(QString::fromLatin1(WORD_NAMES[wordIndex]));
        label->setFont(fixed);
        words[wordIndex] = new QLineEdit;
        words[wordIndex]->setFont(fixed);
        words[wordIndex]->setInputMask(QStringLiteral(">HHHH"));
        words[wordIndex]->setMaximumWidth(words[wordIndex]->fontMetrics().horizontalAdvance(QStringLiteral("00000000")));
        connect(words[wordIndex], &QLineEdit::editingFinished, this, &RegistersView::applyWords);
        wordGrid->addWidget(label, wordIndex / 2, (wordIndex % 2) * 2);
        wordGrid->addWidget(words[wordIndex], wordIndex / 2, (wordIndex % 2) * 2 + 1);
    }

    QHBoxLayout *flagRow = new QHBoxLayout;
    for (int flagIndex = 0; flagIndex < registers_view::FLAG_COUNT; flagIndex++)
    {
        flags[flagIndex] = new QCheckBox(QString::fromLatin1(FLAG_NAMES[flagIndex]));
        connect(flags[flagIndex], &QCheckBox::clicked, this, &RegistersView::applyFlags);
        flagRow->addWidget(flags[flagIndex]);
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
    for (int ioIndex = 0; ioIndex < registers_view::IO_COUNT; ioIndex++)
    {
        QLabel *name = new QLabel(QString::fromLatin1(registers_view::IO_NAMES[ioIndex]));
        name->setFont(fixed);
        ioLabels[ioIndex] = new QLabel;
        ioLabels[ioIndex]->setFont(fixed);
        ioLabels[ioIndex]->setTextInteractionFlags(Qt::TextSelectableByMouse);
        ioGrid->addWidget(name, ioIndex / 2, (ioIndex % 2) * 2);
        ioGrid->addWidget(ioLabels[ioIndex], ioIndex / 2, (ioIndex % 2) * 2 + 1);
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
        for (QLabel *value : ioLabels) value->clear();
        setEditable(false);
        return;
    }

    const CPUState state = emulator->getCPUState();
    const std::array<uint16_t, registers_view::WORD_COUNT> values =
    {
        static_cast<uint16_t>(state.registerA << 8 | state.registerF), static_cast<uint16_t>(state.registerB << 8 | state.registerC),
        static_cast<uint16_t>(state.registerD << 8 | state.registerE), static_cast<uint16_t>(state.registerH << 8 | state.registerL),
        state.sp, state.pc,
    };
    for (int wordIndex = 0; wordIndex < registers_view::WORD_COUNT; wordIndex++)
    {
        // Don't overwrite what the user is typing
        if (words[wordIndex]->hasFocus() && words[wordIndex]->isModified()) continue;
        words[wordIndex]->setText(hex::word(values[wordIndex]));
        words[wordIndex]->setModified(false);
    }
    for (int wordIndex = 0; wordIndex < registers_view::FLAG_COUNT; wordIndex++)
        flags[wordIndex]->setChecked((state.registerF >> (registers_view::FIRST_FLAG_BIT - wordIndex)) & 1);
    ime->setChecked(state.ime);
    cpuMode->setText(state.stopped ? tr("STOP") : state.halted ? tr("HALT") : QString());
    for (int wordIndex = 0; wordIndex < registers_view::IO_COUNT; wordIndex++)
        ioLabels[wordIndex]->setText(hex::byte(emulator->peek(registers_view::IO_ADDRESSES[wordIndex])));
}

void RegistersView::applyWords()
{
    if (!emulator || words[0]->isReadOnly()) return;
    std::array<uint16_t, registers_view::WORD_COUNT> values{};
    for (int wordIndex = 0; wordIndex < registers_view::WORD_COUNT; wordIndex++)
    {
        // A half-typed value is left as it was
        if (!words[wordIndex]->hasAcceptableInput() || !hex::parseWord(words[wordIndex]->text(), values[wordIndex]))
        {
            refresh();
            return;
        }
    }
    CPUState state = emulator->getCPUState();
    state.registerA = static_cast<uint8_t>(values[registers_view::AF] >> 8);
    state.registerF = static_cast<uint8_t>(values[registers_view::AF]);
    state.registerB = static_cast<uint8_t>(values[registers_view::BC] >> 8);
    state.registerC = static_cast<uint8_t>(values[registers_view::BC]);
    state.registerD = static_cast<uint8_t>(values[registers_view::DE] >> 8);
    state.registerE = static_cast<uint8_t>(values[registers_view::DE]);
    state.registerH = static_cast<uint8_t>(values[registers_view::HL] >> 8);
    state.registerL = static_cast<uint8_t>(values[registers_view::HL]);
    state.sp = values[registers_view::SP];
    state.pc = values[registers_view::PC];
    apply(state);
}

void RegistersView::applyFlags()
{
    if (!emulator) return;
    CPUState state = emulator->getCPUState();
    uint8_t flagBits = 0;
    for (int flagIndex = 0; flagIndex < registers_view::FLAG_COUNT; flagIndex++)
        if (flags[flagIndex]->isChecked()) flagBits = static_cast<uint8_t>(flagBits | 1 << (registers_view::FIRST_FLAG_BIT - flagIndex));
    state.registerF = flagBits;
    state.ime = ime->isChecked();
    apply(state);
}

void RegistersView::apply(const CPUState &state)
{
    const CPUState stateBefore = emulator->getCPUState();
    const bool changed = state.registerA != stateBefore.registerA || state.registerF != stateBefore.registerF || state.registerB != stateBefore.registerB || state.registerC != stateBefore.registerC ||
                         state.registerD != stateBefore.registerD || state.registerE != stateBefore.registerE || state.registerH != stateBefore.registerH || state.registerL != stateBefore.registerL ||
                         state.sp != stateBefore.sp || state.pc != stateBefore.pc || state.ime != stateBefore.ime;
    if (!changed) return;
    emulator->setCPUState(state);
    for (QLineEdit *word : words) word->setModified(false);
    refresh();
    if (listener) listener->registersEdited();
}
