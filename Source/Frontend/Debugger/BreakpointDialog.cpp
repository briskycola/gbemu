#include "Frontend/Debugger/BreakpointDialog.hpp"
#include "Frontend/Debugger/Hex.hpp"
#include "Frontend/Debugger/Places.hpp"
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>

BreakpointDialog::BreakpointDialog(const Debugger &debugger, QWidget *parent) :
    QDialog(parent),
    debugger(debugger)
{
    setWindowTitle(tr("Breakpoint"));
    const QFont fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);

    kind = new QComboBox;
    kind->addItem(tr("Run the instruction at"));
    kind->addItem(tr("Read from"));
    kind->addItem(tr("Write to"));
    kind->addItem(tr("Read from or write to"));
    connect(kind, &QComboBox::currentIndexChanged, this, &BreakpointDialog::kindChanged);

    start = new QLineEdit;
    start->setFont(fixed);
    start->setPlaceholderText(tr("Hex address or label"));
    connect(start, &QLineEdit::textEdited, this, &BreakpointDialog::offerBank);
    end = new QLineEdit;
    end->setFont(fixed);
    end->setPlaceholderText(tr("Optional"));
    endLabel = new QLabel(tr("Through:"));

    onlyInBank = new QCheckBox(tr("Only in bank"));
    onlyInBank->setToolTip(tr("Games switch ROM banks in and out at 4000-7FFF, so different code runs "
                              "at the same address. BOOT is the boot ROM."));
    bank = new QLineEdit;
    bank->setFont(fixed);
    bank->setMaximumWidth(bank->fontMetrics().horizontalAdvance(QStringLiteral("BOOT00")));
    bank->setEnabled(false);
    connect(onlyInBank, &QCheckBox::toggled, bank, &QLineEdit::setEnabled);
    QHBoxLayout *bankRow = new QHBoxLayout;
    bankRow->addWidget(onlyInBank);
    bankRow->addWidget(bank);
    bankRow->addStretch();

    condition = new QLineEdit;
    condition->setFont(fixed);
    condition->setPlaceholderText(tr("Optional, such as a == $05 && [hl] != 0"));
    condition->setToolTip(tr("Registers (a, b, hl, sp, pc…), flags (zf, nf, hf, cf), ime, [address] for "
                             "memory, and for watchpoints value and address. Compare with == != < <= > >=, "
                             "combine with && and ||, negate with !. Numbers are $hex or decimal."));

    problem = new QLabel;
    problem->setStyleSheet(QStringLiteral("color: #c03030"));
    problem->setWordWrap(true);
    problem->hide();

    QFormLayout *form = new QFormLayout;
    form->addRow(tr("Pause when the game does:"), kind);
    form->addRow(tr("Address:"), start);
    form->addRow(endLabel, end);
    form->addRow(QString(), bankRow);
    form->addRow(tr("Condition:"), condition);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &BreakpointDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &BreakpointDialog::reject);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(problem);
    layout->addWidget(buttons);

    kindChanged();
}

bool BreakpointDialog::isWatchpoint() const
{
    return kind->currentIndex() != EXECUTE;
}

void BreakpointDialog::kindChanged()
{
    // A watchpoint can cover a range; banks are for breakpoints
    const bool watching = isWatchpoint();
    endLabel->setVisible(watching);
    end->setVisible(watching);
    onlyInBank->setVisible(!watching);
    bank->setVisible(!watching);
    setWindowTitle(watching ? tr("Watchpoint") : tr("Breakpoint"));
}

void BreakpointDialog::offerBank()
{
    uint16_t address = 0;
    if (!places::parse(debugger, start->text(), address)) return;
    const int32_t current = debugger.bankAt(address);
    if (current == debugger::ANY_BANK) return;
    bank->setText(current == debugger::BOOT_ROM_BANK ? QStringLiteral("BOOT") : QString::number(current, 16).toUpper());
    onlyInBank->setChecked(places::isBanked(address));
}

void BreakpointDialog::startWith(uint16_t address)
{
    kind->setCurrentIndex(EXECUTE);
    start->setText(hex::word(address));
    offerBank();
}

void BreakpointDialog::startWith(const Breakpoint &breakpoint)
{
    kind->setCurrentIndex(EXECUTE);
    start->setText(hex::word(breakpoint.address));
    onlyInBank->setChecked(breakpoint.bank != debugger::ANY_BANK);
    bank->setEnabled(breakpoint.bank != debugger::ANY_BANK);
    if (breakpoint.bank == debugger::BOOT_ROM_BANK) bank->setText(QStringLiteral("BOOT"));
    else if (breakpoint.bank >= 0) bank->setText(QString::number(breakpoint.bank, 16).toUpper());
    condition->setText(QString::fromStdString(breakpoint.condition.text()));
    editedBreakpoint = breakpoint;
}

void BreakpointDialog::startWith(const Watchpoint &watchpoint)
{
    static const Kind KINDS[] = {READ, WRITE, READ_OR_WRITE};
    kind->setCurrentIndex(KINDS[static_cast<int>(watchpoint.kind)]);
    start->setText(hex::word(watchpoint.start));
    end->setText(watchpoint.end != watchpoint.start ? hex::word(watchpoint.end) : QString());
    condition->setText(QString::fromStdString(watchpoint.condition.text()));
    editedWatchpoint = watchpoint;
}

bool BreakpointDialog::readBank(int32_t &value) const
{
    const QString text = bank->text().trimmed();
    if (text.compare(QStringLiteral("BOOT"), Qt::CaseInsensitive) == 0)
    {
        value = debugger::BOOT_ROM_BANK;
        return true;
    }
    bool isValid = false;
    const uint number = text.toUInt(&isValid, 16);
    if (!isValid || number > 0x1FF) return false;
    value = static_cast<int32_t>(number);
    return true;
}

void BreakpointDialog::accept()
{
    QString message;
    uint16_t first = 0;
    uint16_t last = 0;
    int32_t chosenBank = debugger::ANY_BANK;
    BreakCondition parsedCondition;
    std::string conditionError;

    if (!places::parse(debugger, start->text(), first))
        message = tr("\"%1\" isn't a hex address or a label.").arg(start->text().trimmed());
    else if (isWatchpoint() && !end->text().trimmed().isEmpty() && !places::parse(debugger, end->text(), last))
        message = tr("\"%1\" isn't a hex address or a label.").arg(end->text().trimmed());
    else if (!isWatchpoint() && onlyInBank->isChecked() && !readBank(chosenBank))
        message = tr("The bank should be a hex number up to 1FF, or BOOT.");
    else if (!BreakCondition::parse(condition->text().toStdString(), isWatchpoint(), parsedCondition, conditionError))
        message = QString::fromStdString(conditionError) + QLatin1Char('.');

    if (!message.isEmpty())
    {
        problem->setText(message);
        problem->show();
        return;
    }

    if (isWatchpoint())
    {
        static const WatchKind KINDS[] = {WatchKind::Read, WatchKind::Read, WatchKind::Write, WatchKind::ReadOrWrite};
        editedWatchpoint.start = first;
        editedWatchpoint.end = end->text().trimmed().isEmpty() ? first : last;
        editedWatchpoint.kind = KINDS[kind->currentIndex()];
        editedWatchpoint.condition = parsedCondition;
    }
    else
    {
        editedBreakpoint.address = first;
        editedBreakpoint.bank = onlyInBank->isChecked() ? chosenBank : debugger::ANY_BANK;
        editedBreakpoint.condition = parsedCondition;
    }
    QDialog::accept();
}
