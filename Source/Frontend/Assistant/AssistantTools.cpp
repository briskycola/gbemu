#include "Frontend/Assistant/AssistantTools.hpp"
#include "Core/Cartridge/CartridgeMetadata.hpp"
#include "Core/Emulator.hpp"
#include "Debugger/BreakCondition.hpp"
#include "Debugger/Debugger.hpp"
#include "Frontend/Debugger/Hex.hpp"
#include "Frontend/Debugger/Places.hpp"
#include <QJsonValue>
#include <QStringList>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace assistant_tools
{
    // The tools' names
    static const QString GET_GAME_INFO     = QStringLiteral("get_game_info");
    static const QString GET_REGISTERS     = QStringLiteral("get_registers");
    static const QString SET_REGISTERS     = QStringLiteral("set_registers");
    static const QString READ_MEMORY       = QStringLiteral("read_memory");
    static const QString WRITE_MEMORY      = QStringLiteral("write_memory");
    static const QString DISASSEMBLE       = QStringLiteral("disassemble");
    static const QString LOOKUP_SYMBOL     = QStringLiteral("lookup_symbol");
    static const QString LIST_BREAKPOINTS  = QStringLiteral("list_breakpoints");
    static const QString ADD_BREAKPOINT    = QStringLiteral("add_breakpoint");
    static const QString REMOVE_BREAKPOINT = QStringLiteral("remove_breakpoint");
    static const QString ADD_WATCHPOINT    = QStringLiteral("add_watchpoint");
    static const QString REMOVE_WATCHPOINT = QStringLiteral("remove_watchpoint");
    static const QString PAUSE             = QStringLiteral("pause");
    static const QString RESUME            = QStringLiteral("resume");
    static const QString STEP              = QStringLiteral("step");
    static const QString RUN_TO            = QStringLiteral("run_to");
    static const QString PRESS_BUTTONS     = QStringLiteral("press_buttons");
    static const QString WAIT_FRAMES       = QStringLiteral("wait_frames");
    static const QString RESET             = QStringLiteral("reset");

    // The buttons' names, in the order of GBButton
    static const std::array<QString, BUTTON_COUNT> BUTTON_NAMES =
        {QStringLiteral("up"), QStringLiteral("down"), QStringLiteral("left"), QStringLiteral("right"),
         QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("select"), QStringLiteral("start")};

    // The registers set_registers takes, and how many bits each has
    static const std::vector<std::pair<QString, int>> REGISTERS =
        {{QStringLiteral("a"), 8}, {QStringLiteral("f"), 8}, {QStringLiteral("b"), 8}, {QStringLiteral("c"), 8},
         {QStringLiteral("d"), 8}, {QStringLiteral("e"), 8}, {QStringLiteral("h"), 8}, {QStringLiteral("l"), 8},
         {QStringLiteral("sp"), 16}, {QStringLiteral("pc"), 16}};
}

AssistantTools::AssistantTools(GameControl &control, ToolListener &listener) : control(control), listener(listener)
{
    timeout.setSingleShot(true);
    connect(&timeout, &QTimer::timeout, this, &AssistantTools::timedOut);
}

QJsonArray AssistantTools::definitions()
{
    const QJsonObject condition = property(QStringLiteral("string"),
        QStringLiteral("Optional. Pauses only when this holds, such as \"a == $05\" or \"[hl] != 0 && zf\". "
                       "Registers a-l, af, bc, de, hl, sp, pc; flags zf nf hf cf; ime; [address] for memory; "
                       "== != < <= > >= && || !."));
    QJsonObject registers;
    for (const std::pair<QString, int> &registerEntry : assistant_tools::REGISTERS)
        registers[registerEntry.first] = property(QStringLiteral("integer"),
            QStringLiteral("New value, 0 to %1").arg(registerEntry.second == 8 ? 255 : 65535));
    QJsonObject buttonItem{{QStringLiteral("type"), QStringLiteral("string")}};
    QJsonArray buttonNames;
    for (const QString &name : assistant_tools::BUTTON_NAMES) buttonNames.append(name);
    buttonItem[QStringLiteral("enum")] = buttonNames;
    QJsonObject buttons = property(QStringLiteral("array"), QStringLiteral("The buttons to hold together"));
    buttons[QStringLiteral("items")] = buttonItem;
    QJsonObject bytes = property(QStringLiteral("array"), QStringLiteral("The bytes to write, each 0 to 255"));
    bytes[QStringLiteral("items")] = QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")}};
    QJsonObject kind = property(QStringLiteral("string"), QStringLiteral("Which accesses pause. Default write."));
    kind[QStringLiteral("enum")] = QJsonArray{QStringLiteral("read"), QStringLiteral("write"), QStringLiteral("read_write")};
    QJsonObject stepKind = property(QStringLiteral("string"),
        QStringLiteral("into: one instruction. over: one instruction, running a CALL or RST to its return. "
                       "out: until the current subroutine returns. frame: to the start of the next frame."));
    stepKind[QStringLiteral("enum")] = QJsonArray{QStringLiteral("into"), QStringLiteral("over"),
                                                  QStringLiteral("out"), QStringLiteral("frame")};

    return QJsonArray
    {
        function(assistant_tools::GET_GAME_INFO, QStringLiteral("The open game's title and cartridge, whether it is running or "
                                               "paused in the debugger (and why), and where the CPU is.")),
        function(assistant_tools::GET_REGISTERS, QStringLiteral("The CPU registers, flags, IME and whether it is halted.")),
        function(assistant_tools::SET_REGISTERS, QStringLiteral("Changes CPU registers. Only while paused in the debugger. "
                                               "The user is asked to confirm."), registers),
        function(assistant_tools::READ_MEMORY, QStringLiteral("Reads up to 256 bytes of memory as the CPU sees it, as a hex dump."),
                 QJsonObject{{QStringLiteral("address"), addressProperty(QStringLiteral("Where to start"))},
                             {QStringLiteral("length"), property(QStringLiteral("integer"),
                                  QStringLiteral("How many bytes, 1 to 256. Default 16."))}},
                 {QStringLiteral("address")}),
        function(assistant_tools::WRITE_MEMORY, QStringLiteral("Writes up to 256 bytes as the CPU would: writes to ROM go to the "
                                              "cartridge's controller, and I/O registers react. The user is asked to "
                                              "confirm."),
                 QJsonObject{{QStringLiteral("address"), addressProperty(QStringLiteral("Where to start"))},
                             {QStringLiteral("bytes"), bytes}},
                 {QStringLiteral("address"), QStringLiteral("bytes")}),
        function(assistant_tools::DISASSEMBLE, QStringLiteral("Disassembles instructions in RGBDS syntax, with labels. The current "
                                             "instruction is marked with ->."),
                 QJsonObject{{QStringLiteral("address"), addressProperty(QStringLiteral("Where to start. Default PC"))},
                             {QStringLiteral("count"), property(QStringLiteral("integer"),
                                  QStringLiteral("How many instructions, 1 to 50. Default 10."))}}),
        function(assistant_tools::LOOKUP_SYMBOL, QStringLiteral("Finds where a label from the symbol file is."),
                 QJsonObject{{QStringLiteral("name"), property(QStringLiteral("string"), QStringLiteral("The label"))}},
                 {QStringLiteral("name")}),
        function(assistant_tools::LIST_BREAKPOINTS, QStringLiteral("Lists the breakpoints and watchpoints, numbered.")),
        function(assistant_tools::ADD_BREAKPOINT, QStringLiteral("Pauses before the instruction at an address, in the bank there now."),
                 QJsonObject{{QStringLiteral("address"), addressProperty(QStringLiteral("The instruction"))},
                             {QStringLiteral("condition"), condition}},
                 {QStringLiteral("address")}),
        function(assistant_tools::REMOVE_BREAKPOINT, QStringLiteral("Removes a breakpoint by its number from list_breakpoints."),
                 QJsonObject{{QStringLiteral("number"), property(QStringLiteral("integer"), QStringLiteral("From 1"))}},
                 {QStringLiteral("number")}),
        function(assistant_tools::ADD_WATCHPOINT, QStringLiteral("Pauses after an instruction reads or writes an address or range. "
                                                "In its condition, value is the byte and address the address."),
                 QJsonObject{{QStringLiteral("start"), addressProperty(QStringLiteral("The first address"))},
                             {QStringLiteral("end"), addressProperty(QStringLiteral("The last address. Default start"))},
                             {QStringLiteral("kind"), kind},
                             {QStringLiteral("condition"), condition}},
                 {QStringLiteral("start")}),
        function(assistant_tools::REMOVE_WATCHPOINT, QStringLiteral("Removes a watchpoint by its number from list_breakpoints."),
                 QJsonObject{{QStringLiteral("number"), property(QStringLiteral("integer"), QStringLiteral("From 1"))}},
                 {QStringLiteral("number")}),
        function(assistant_tools::PAUSE, QStringLiteral("Pauses the game in the debugger, before the next instruction.")),
        function(assistant_tools::RESUME, QStringLiteral("Lets the game run, from the debugger or Emulation > Pause.")),
        function(assistant_tools::STEP, QStringLiteral("Steps while paused in the debugger, then reports where it paused."),
                 QJsonObject{{QStringLiteral("kind"), stepKind}}, {QStringLiteral("kind")}),
        function(assistant_tools::RUN_TO, QStringLiteral("Runs until the CPU reaches an address, or a breakpoint, and pauses."),
                 QJsonObject{{QStringLiteral("address"), addressProperty(QStringLiteral("Where to stop"))}},
                 {QStringLiteral("address")}),
        function(assistant_tools::PRESS_BUTTONS, QStringLiteral("Holds Game Boy buttons for some frames (60 frames is about a "
                                               "second), then lets go. The game must be running."),
                 QJsonObject{{QStringLiteral("buttons"), buttons},
                             {QStringLiteral("frames"), property(QStringLiteral("integer"),
                                  QStringLiteral("How long to hold them, 1 to 600. Default 6."))}},
                 {QStringLiteral("buttons")}),
        function(assistant_tools::WAIT_FRAMES, QStringLiteral("Lets the game run for some frames without touching anything."),
                 QJsonObject{{QStringLiteral("frames"), property(QStringLiteral("integer"),
                                  QStringLiteral("1 to 600"))}},
                 {QStringLiteral("frames")}),
        function(assistant_tools::RESET, QStringLiteral("Restarts the game like switching the console off and on. The save is "
                                       "kept. The user is asked to confirm.")),
    };
}

bool AssistantTools::isRisky(const QString &name)
{
    return name == assistant_tools::RESET || name == assistant_tools::WRITE_MEMORY || name == assistant_tools::SET_REGISTERS;
}

QString AssistantTools::describe(const QString &name, const QJsonObject &arguments)
{
    const QString address = arguments.value(QStringLiteral("address")).toString();
    if (name == assistant_tools::RESET) return QStringLiteral("Reset the game");
    if (name == assistant_tools::WRITE_MEMORY)
    {
        QStringList bytes;
        for (const QJsonValue &byte : arguments.value(QStringLiteral("bytes")).toArray())
            bytes << hex::byte(static_cast<uint8_t>(byte.toInt()));
        return QStringLiteral("Write %1 to %2").arg(bytes.join(QLatin1Char(' ')), address);
    }
    if (name == assistant_tools::SET_REGISTERS)
    {
        QStringList changes;
        for (const std::pair<QString, int> &registerEntry : assistant_tools::REGISTERS)
        {
            if (!arguments.contains(registerEntry.first)) continue;
            const int value = arguments.value(registerEntry.first).toInt();
            changes << QStringLiteral("%1 = $%2").arg(registerEntry.first.toUpper(),
                registerEntry.second == 8 ? hex::byte(static_cast<uint8_t>(value)) : hex::word(static_cast<uint16_t>(value)));
        }
        return QStringLiteral("Set %1").arg(changes.join(QStringLiteral(", ")));
    }
    if (name == assistant_tools::PRESS_BUTTONS)
    {
        return QStringLiteral("Press %1 for %2 frames").arg(buttonList(arguments.value(QStringLiteral("buttons")).toArray()))
            .arg(arguments.value(QStringLiteral("frames")).toInt(assistant_tools::DEFAULT_PRESS_FRAMES));
    }
    if (name == assistant_tools::READ_MEMORY)
        return QStringLiteral("Read %1 bytes at %2").arg(arguments.value(QStringLiteral("length")).toInt(16)).arg(address);
    if (name == assistant_tools::DISASSEMBLE) return address.isEmpty() ? QStringLiteral("Disassemble at PC") : QStringLiteral("Disassemble at %1").arg(address);
    if (name == assistant_tools::ADD_BREAKPOINT) return QStringLiteral("Add a breakpoint at %1").arg(address);
    if (name == assistant_tools::ADD_WATCHPOINT) return QStringLiteral("Watch %1").arg(arguments.value(QStringLiteral("start")).toString());
    if (name == assistant_tools::STEP) return QStringLiteral("Step %1").arg(arguments.value(QStringLiteral("kind")).toString());
    if (name == assistant_tools::RUN_TO) return QStringLiteral("Run to %1").arg(address);
    if (name == assistant_tools::WAIT_FRAMES) return QStringLiteral("Wait %1 frames").arg(arguments.value(QStringLiteral("frames")).toInt());
    if (name == assistant_tools::LOOKUP_SYMBOL) return QStringLiteral("Look up %1").arg(arguments.value(QStringLiteral("name")).toString());
    QString words = name;
    words.replace(QLatin1Char('_'), QLatin1Char(' '));
    words[0] = words[0].toUpper();
    return words;
}

void AssistantTools::call(const QString &name, const QJsonObject &arguments)
{
    if (isWaiting())
    {
        report(ToolResult::failed(QStringLiteral("Another tool is still running.")));
        return;
    }
    if (!control.currentEmulator())
    {
        report(ToolResult::failed(QStringLiteral("No game is open. The user has to open one with File > Open ROM.")));
        return;
    }

    if (name == assistant_tools::PAUSE) pause();
    else if (name == assistant_tools::STEP) step(arguments);
    else if (name == assistant_tools::RUN_TO) runTo(arguments);
    else if (name == assistant_tools::PRESS_BUTTONS) pressButtons(arguments);
    else if (name == assistant_tools::WAIT_FRAMES) waitFrames(arguments);
    else if (name == assistant_tools::GET_GAME_INFO) report(gameInfo());
    else if (name == assistant_tools::GET_REGISTERS) report(ToolResult::ok(registersText()));
    else if (name == assistant_tools::SET_REGISTERS) report(setRegisters(arguments));
    else if (name == assistant_tools::READ_MEMORY) report(readMemory(arguments));
    else if (name == assistant_tools::WRITE_MEMORY) report(writeMemory(arguments));
    else if (name == assistant_tools::DISASSEMBLE) report(disassemble(arguments));
    else if (name == assistant_tools::LOOKUP_SYMBOL) report(lookupSymbol(arguments));
    else if (name == assistant_tools::LIST_BREAKPOINTS) report(listBreakpoints());
    else if (name == assistant_tools::ADD_BREAKPOINT) report(addBreakpoint(arguments));
    else if (name == assistant_tools::REMOVE_BREAKPOINT) report(removeBreakpoint(arguments));
    else if (name == assistant_tools::ADD_WATCHPOINT) report(addWatchpoint(arguments));
    else if (name == assistant_tools::REMOVE_WATCHPOINT) report(removeWatchpoint(arguments));
    else if (name == assistant_tools::RESET) report(reset());
    else if (name == assistant_tools::RESUME)
    {
        control.run();
        report(ToolResult::ok(QStringLiteral("Running.")));
    }
    else report(ToolResult::failed(QStringLiteral("There is no tool called %1.").arg(name)));
}

// Helpers

QJsonObject AssistantTools::property(const QString &type, const QString &description)
{
    return QJsonObject{{QStringLiteral("type"), type}, {QStringLiteral("description"), description}};
}

QJsonObject AssistantTools::addressProperty(const QString &description)
{
    return property(QStringLiteral("string"),
                    description + QStringLiteral(". Hex such as \"$C0A0\", or a label from the symbol file."));
}

QJsonObject AssistantTools::function(const QString &name, const QString &description, const QJsonObject &properties,
                                     const QStringList &required)
{
    QJsonObject parameters{{QStringLiteral("type"), QStringLiteral("object")},
                           {QStringLiteral("properties"), properties}};
    if (!required.isEmpty()) parameters[QStringLiteral("required")] = QJsonArray::fromStringList(required);
    const QJsonObject definition{{QStringLiteral("name"), name},
                                 {QStringLiteral("description"), description},
                                 {QStringLiteral("parameters"), parameters}};
    return QJsonObject{{QStringLiteral("type"), QStringLiteral("function")}, {QStringLiteral("function"), definition}};
}

bool AssistantTools::parseHex(QString text, uint32_t &value)
{
    text = text.trimmed();
    if (text.startsWith(QLatin1Char('$'))) text.remove(0, 1);
    else if (text.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive)) text.remove(0, 2);
    bool isValid = false;
    value = text.toUInt(&isValid, 16);
    return isValid && !text.isEmpty();
}

bool AssistantTools::integer(const QJsonObject &arguments, const QString &key, int fallback, int &value)
{
    const QJsonValue argumentValue = arguments.value(key);
    if (argumentValue.isUndefined() || argumentValue.isNull())
    {
        value = fallback;
        return true;
    }
    if (!argumentValue.isDouble()) return false;
    const double number = argumentValue.toDouble();
    value = static_cast<int>(number);
    return static_cast<double>(value) == number;
}

QString AssistantTools::flags(uint8_t flagBits)
{
    return QStringLiteral("Z=%1 N=%2 H=%3 C=%4")
        .arg((flagBits >> 7) & 1).arg((flagBits >> 6) & 1).arg((flagBits >> 5) & 1).arg((flagBits >> 4) & 1);
}

QString AssistantTools::buttonList(const QJsonArray &buttons)
{
    QStringList names;
    for (const QJsonValue &button : buttons) names << button.toString().toLower();
    return names.join(QStringLiteral(" + "));
}

// Waiting

void AssistantTools::waitForFrames(int frames, const QString &description)
{
    waiting = Waiting::Frames;
    framesLeft = frames;
    pendingWhat = description;
    timeout.start(frames * assistant_tools::MILLISECONDS_PER_FRAME + assistant_tools::FRAME_WAIT_SLACK_MILLISECONDS);
}

void AssistantTools::waitForPause(const QString &description)
{
    waiting = Waiting::Pause;
    pendingWhat = description;
    timeout.start(assistant_tools::PAUSE_WAIT_MILLISECONDS);
}

void AssistantTools::finish(const ToolResult &result)
{
    timeout.stop();
    releaseButtons();
    waiting = Waiting::Nothing;
    report(result);
}

void AssistantTools::report(const ToolResult &result)
{
    listener.toolFinished(result);
}

void AssistantTools::releaseButtons()
{
    Emulator *emulator = control.currentEmulator();
    for (size_t button = 0; button < held.size(); button++)
    {
        if (held[button] && emulator) emulator->buttonReleased(static_cast<GBButton>(button));
        held[button] = false;
    }
}

void AssistantTools::frameDone()
{
    if (waiting != Waiting::Frames) return;
    // Holding them again each frame keeps them down even if the main window
    // let go of every button, as it does when it loses focus
    Emulator *emulator = control.currentEmulator();
    for (size_t button = 0; button < held.size(); button++)
        if (held[button] && emulator) emulator->buttonPressed(static_cast<GBButton>(button));
    if (--framesLeft > 0) return;
    finish(ToolResult::ok(pendingWhat));
}

void AssistantTools::paused()
{
    if (waiting == Waiting::Nothing) return;
    const QString pausePlace = control.pauseDescription();
    if (waiting == Waiting::Pause) finish(ToolResult::ok(pausePlace + QLatin1Char('.')));
    else finish(ToolResult::ok(QStringLiteral("Stopped early with %1 frames left. %2.").arg(framesLeft).arg(pausePlace)));
}

void AssistantTools::gameChanged()
{
    if (waiting == Waiting::Nothing) return;
    // The buttons belonged to the old game, which may be gone
    held.fill(false);
    finish(ToolResult::failed(QStringLiteral("The game was reset or closed before this finished.")));
}

void AssistantTools::cancel()
{
    timeout.stop();
    releaseButtons();
    waiting = Waiting::Nothing;
}

void AssistantTools::timedOut()
{
    if (waiting == Waiting::Pause)
    {
        finish(ToolResult::failed(QStringLiteral("The debugger didn't pause within %1 seconds; the game is still "
                                                 "running. Call pause to stop it.")
            .arg(assistant_tools::PAUSE_WAIT_MILLISECONDS / 1000)));
        return;
    }
    finish(ToolResult::failed(QStringLiteral("The game didn't run its frames (%1 left). It may be paused from "
                                             "Emulation > Pause or waiting for the link cable; call resume first.")
        .arg(framesLeft)));
}

// Reading arguments

bool AssistantTools::address(const QJsonObject &arguments, const QString &key, uint16_t &value, QString &error) const
{
    const QString text = arguments.value(key).toString().trimmed();
    if (text.isEmpty())
    {
        error = QStringLiteral("%1 is missing.").arg(key);
        return false;
    }
    uint32_t bank = 0;
    if (control.currentDebugger().getSymbols().find(text.toStdString(), bank, value)) return true;
    uint32_t number = 0;
    if (parseHex(text, number) && number <= 0xFFFF)
    {
        value = static_cast<uint16_t>(number);
        return true;
    }
    error = QStringLiteral("%1 \"%2\" is neither a hex address ($0000 to $FFFF) nor a label.").arg(key, text);
    return false;
}

QString AssistantTools::place(uint16_t address) const
{
    QString text = places::current(control.currentDebugger(), address);
    const std::string label = control.currentDebugger().labelAt(address);
    if (!label.empty()) text += QStringLiteral(" (%1)").arg(QString::fromStdString(label));
    return text;
}

// The tools

ToolResult AssistantTools::gameInfo() const
{
    const CartridgeInfo &cartridgeInfo = control.currentEmulator()->getCartridgeInfo();
    QString title;
    for (const char character : cartridgeInfo.title)
        if (character >= ' ' && character <= '~') title += QChar(character);
    QStringList lines;
    lines << QStringLiteral("Title: %1").arg(title.trimmed().isEmpty() ? QStringLiteral("(none)") : title.trimmed());
    lines << QStringLiteral("Cartridge: %1, ROM %2")
                 .arg(QString::fromStdString(cartridgeTypeName(cartridgeInfo.typeCode)),
                      QString::fromStdString(describeROM(cartridgeInfo.romSize)));
    lines << (control.isPausedInDebugger() ? control.pauseDescription() : QStringLiteral("Running"));
    lines << QStringLiteral("PC: %1").arg(place(control.currentEmulator()->getCPUState().pc));
    lines << QStringLiteral("Symbols loaded: %1").arg(control.currentDebugger().getSymbols().size());
    return ToolResult::ok(lines.join(QLatin1Char('\n')));
}

QString AssistantTools::registersText() const
{
    const CPUState state = control.currentEmulator()->getCPUState();
    QStringList lines;
    lines << QStringLiteral("A=%1 F=%2 B=%3 C=%4 D=%5 E=%6 H=%7 L=%8")
                 .arg(hex::byte(state.registerA), hex::byte(state.registerF), hex::byte(state.registerB), hex::byte(state.registerC),
                      hex::byte(state.registerD), hex::byte(state.registerE), hex::byte(state.registerH), hex::byte(state.registerL));
    lines << QStringLiteral("SP=%1 PC=%2").arg(hex::word(state.sp), place(state.pc));
    lines << flags(state.registerF) + QStringLiteral(" IME=%1").arg(state.ime ? 1 : 0)
                 + (state.halted ? QStringLiteral(" (halted)") : QString())
                 + (state.stopped ? QStringLiteral(" (stopped)") : QString());
    if (!control.isPausedInDebugger()) lines << QStringLiteral("(The game is running, so these are already changing.)");
    return lines.join(QLatin1Char('\n'));
}

ToolResult AssistantTools::setRegisters(const QJsonObject &arguments)
{
    if (!control.isPausedInDebugger())
        return ToolResult::failed(QStringLiteral("Registers can only be changed while paused. Call pause first."));
    CPUState state = control.currentEmulator()->getCPUState();
    const std::array<uint8_t *, 8> bytes = {&state.registerA, &state.registerF, &state.registerB, &state.registerC, &state.registerD, &state.registerE, &state.registerH, &state.registerL};
    int changed = 0;
    for (size_t index = 0; index < assistant_tools::REGISTERS.size(); index++)
    {
        const QString &name = assistant_tools::REGISTERS[index].first;
        if (!arguments.contains(name)) continue;
        int value = 0;
        const int maximum = assistant_tools::REGISTERS[index].second == 8 ? 0xFF : 0xFFFF;
        if (!integer(arguments, name, 0, value) || value < 0 || value > maximum)
            return ToolResult::failed(QStringLiteral("%1 must be a whole number from 0 to %2.").arg(name).arg(maximum));
        if (index < bytes.size()) *bytes[index] = static_cast<uint8_t>(value);
        else if (name == QStringLiteral("sp")) state.sp = static_cast<uint16_t>(value);
        else state.pc = static_cast<uint16_t>(value);
        changed++;
    }
    if (changed == 0) return ToolResult::failed(QStringLiteral("No registers were given."));
    // The low 4 bits of F are always 0
    state.registerF &= 0xF0;
    control.currentEmulator()->setCPUState(state);
    control.stateChanged();
    return ToolResult::ok(QStringLiteral("Done.\n") + registersText());
}

ToolResult AssistantTools::readMemory(const QJsonObject &arguments) const
{
    uint16_t start = 0;
    QString error;
    if (!address(arguments, QStringLiteral("address"), start, error)) return ToolResult::failed(error);
    int length = 0;
    if (!integer(arguments, QStringLiteral("length"), 16, length) || length < 1 || length > assistant_tools::MAX_MEMORY_BYTES)
        return ToolResult::failed(QStringLiteral("length must be from 1 to %1.").arg(assistant_tools::MAX_MEMORY_BYTES));
    length = std::min(length, 0x10000 - start);

    const Emulator *emulator = control.currentEmulator();
    QStringList lines;
    for (int offset = 0; offset < length; offset += 16)
    {
        const uint16_t lineStart = static_cast<uint16_t>(start + offset);
        QStringList bytes;
        for (int column = 0; column < 16 && offset + column < length; column++)
            bytes << hex::byte(emulator->peek(static_cast<uint16_t>(lineStart + column)));
        lines << QStringLiteral("%1: %2").arg(hex::word(lineStart), bytes.join(QLatin1Char(' ')));
    }
    return ToolResult::ok(lines.join(QLatin1Char('\n')));
}

ToolResult AssistantTools::writeMemory(const QJsonObject &arguments)
{
    uint16_t start = 0;
    QString error;
    if (!address(arguments, QStringLiteral("address"), start, error)) return ToolResult::failed(error);
    const QJsonArray bytes = arguments.value(QStringLiteral("bytes")).toArray();
    if (bytes.isEmpty() || bytes.size() > assistant_tools::MAX_MEMORY_BYTES)
        return ToolResult::failed(QStringLiteral("bytes must hold 1 to %1 bytes.").arg(assistant_tools::MAX_MEMORY_BYTES));
    if (start + bytes.size() > 0x10000) return ToolResult::failed(QStringLiteral("The bytes run past $FFFF."));

    std::vector<uint8_t> values;
    for (const QJsonValue &byte : bytes)
    {
        const double number = byte.toDouble(-1);
        if (!byte.isDouble() || number < 0 || number > 255 || static_cast<double>(static_cast<int>(number)) != number)
            return ToolResult::failed(QStringLiteral("Every byte must be a whole number from 0 to 255."));
        values.push_back(static_cast<uint8_t>(number));
    }
    Emulator *emulator = control.currentEmulator();
    for (size_t offset = 0; offset < values.size(); offset++)
        emulator->poke(static_cast<uint16_t>(start + offset), values[offset]);
    control.stateChanged();
    return ToolResult::ok(QStringLiteral("Wrote %1 byte(s) at %2.").arg(values.size()).arg(place(start)));
}

ToolResult AssistantTools::disassemble(const QJsonObject &arguments) const
{
    const uint16_t pc = control.currentEmulator()->getCPUState().pc;
    uint16_t currentAddress = pc;
    QString error;
    if (arguments.contains(QStringLiteral("address")) && !address(arguments, QStringLiteral("address"), currentAddress, error))
        return ToolResult::failed(error);
    int count = 0;
    if (!integer(arguments, QStringLiteral("count"), assistant_tools::DEFAULT_DISASSEMBLY_LINES, count)
        || count < 1 || count > assistant_tools::MAX_DISASSEMBLY_LINES)
        return ToolResult::failed(QStringLiteral("count must be from 1 to %1.").arg(assistant_tools::MAX_DISASSEMBLY_LINES));

    const Debugger &debugger = control.currentDebugger();
    QStringList lines;
    uint32_t next = currentAddress;
    for (int line = 0; line < count && next <= 0xFFFF; line++)
    {
        const uint16_t address = static_cast<uint16_t>(next);
        const std::string label = debugger.labelAt(address);
        if (!label.empty()) lines << QString::fromStdString(label) + QLatin1Char(':');
        const Instruction instruction = debugger.disassemble(address);
        lines << QStringLiteral("%1 %2  %3").arg(address == pc ? QStringLiteral("->") : QStringLiteral("  "),
                                                places::current(debugger, address),
                                                QString::fromStdString(instruction.text));
        next += instruction.length;
    }
    return ToolResult::ok(lines.join(QLatin1Char('\n')));
}

ToolResult AssistantTools::lookupSymbol(const QJsonObject &arguments) const
{
    const QString name = arguments.value(QStringLiteral("name")).toString().trimmed();
    const Symbols &symbols = control.currentDebugger().getSymbols();
    if (symbols.empty()) return ToolResult::failed(QStringLiteral("No symbol file is loaded."));
    uint32_t bank = 0;
    uint16_t address = 0;
    if (!symbols.find(name.toStdString(), bank, address))
        return ToolResult::failed(QStringLiteral("There is no label called %1.").arg(name));
    return ToolResult::ok(QStringLiteral("%1 is at %2.").arg(name, places::name(address, static_cast<int32_t>(bank))));
}

ToolResult AssistantTools::listBreakpoints() const
{
    const Debugger &debugger = control.currentDebugger();
    QStringList lines;
    const std::vector<Breakpoint> &breakpoints = debugger.getBreakpoints();
    for (size_t index = 0; index < breakpoints.size(); index++)
    {
        const Breakpoint &breakpoint = breakpoints[index];
        QString line = QStringLiteral("Breakpoint %1: %2").arg(index + 1).arg(places::name(breakpoint.address, breakpoint.bank));
        if (!breakpoint.condition.isEmpty()) line += QStringLiteral(" if %1").arg(QString::fromStdString(breakpoint.condition.text()));
        if (!breakpoint.enabled) line += QStringLiteral(" (disabled)");
        lines << line;
    }
    const std::vector<Watchpoint> &watchpoints = debugger.getWatchpoints();
    for (size_t index = 0; index < watchpoints.size(); index++)
    {
        const Watchpoint &watchpoint = watchpoints[index];
        const QString kind = watchpoint.kind == WatchKind::Read ? QStringLiteral("read")
                           : watchpoint.kind == WatchKind::Write ? QStringLiteral("write") : QStringLiteral("read/write");
        QString range = QLatin1Char('$') + hex::word(watchpoint.start);
        if (watchpoint.end != watchpoint.start) range += QStringLiteral("-$") + hex::word(watchpoint.end);
        QString line = QStringLiteral("Watchpoint %1: %2 %3").arg(index + 1).arg(kind, range);
        if (!watchpoint.condition.isEmpty()) line += QStringLiteral(" if %1").arg(QString::fromStdString(watchpoint.condition.text()));
        if (!watchpoint.enabled) line += QStringLiteral(" (disabled)");
        lines << line;
    }
    if (lines.isEmpty()) return ToolResult::ok(QStringLiteral("No breakpoints or watchpoints."));
    return ToolResult::ok(lines.join(QLatin1Char('\n')));
}

ToolResult AssistantTools::addBreakpoint(const QJsonObject &arguments)
{
    Breakpoint breakpoint;
    QString error;
    if (!address(arguments, QStringLiteral("address"), breakpoint.address, error)) return ToolResult::failed(error);
    std::string conditionError;
    if (!BreakCondition::parse(arguments.value(QStringLiteral("condition")).toString().toStdString(), false,
                               breakpoint.condition, conditionError))
        return ToolResult::failed(QStringLiteral("Bad condition: %1").arg(QString::fromStdString(conditionError)));
    Debugger &debugger = control.currentDebugger();
    breakpoint.bank = debugger.bankAt(breakpoint.address);
    debugger.addBreakpoint(breakpoint);
    control.breakpointsChanged();
    return ToolResult::ok(QStringLiteral("Breakpoint %1 added at %2.")
        .arg(debugger.getBreakpoints().size()).arg(places::name(breakpoint.address, breakpoint.bank)));
}

ToolResult AssistantTools::removeBreakpoint(const QJsonObject &arguments)
{
    Debugger &debugger = control.currentDebugger();
    int number = 0;
    if (!integer(arguments, QStringLiteral("number"), 0, number) || number < 1
        || number > static_cast<int>(debugger.getBreakpoints().size()))
        return ToolResult::failed(QStringLiteral("There is no breakpoint %1. Call list_breakpoints.")
            .arg(arguments.value(QStringLiteral("number")).toVariant().toString()));
    debugger.removeBreakpointAt(static_cast<size_t>(number - 1));
    control.breakpointsChanged();
    return ToolResult::ok(QStringLiteral("Removed breakpoint %1. The ones after it moved up a number.").arg(number));
}

ToolResult AssistantTools::addWatchpoint(const QJsonObject &arguments)
{
    Watchpoint watchpoint;
    QString error;
    if (!address(arguments, QStringLiteral("start"), watchpoint.start, error)) return ToolResult::failed(error);
    watchpoint.end = watchpoint.start;
    if (arguments.contains(QStringLiteral("end")) && !address(arguments, QStringLiteral("end"), watchpoint.end, error))
        return ToolResult::failed(error);
    if (watchpoint.end < watchpoint.start) return ToolResult::failed(QStringLiteral("end is before start."));
    const QString kind = arguments.value(QStringLiteral("kind")).toString(QStringLiteral("write"));
    if (kind == QStringLiteral("read")) watchpoint.kind = WatchKind::Read;
    else if (kind == QStringLiteral("write")) watchpoint.kind = WatchKind::Write;
    else if (kind == QStringLiteral("read_write")) watchpoint.kind = WatchKind::ReadOrWrite;
    else return ToolResult::failed(QStringLiteral("kind must be read, write or read_write."));
    std::string conditionError;
    if (!BreakCondition::parse(arguments.value(QStringLiteral("condition")).toString().toStdString(), true,
                               watchpoint.condition, conditionError))
        return ToolResult::failed(QStringLiteral("Bad condition: %1").arg(QString::fromStdString(conditionError)));
    Debugger &debugger = control.currentDebugger();
    debugger.addWatchpoint(watchpoint);
    control.breakpointsChanged();
    return ToolResult::ok(QStringLiteral("Watchpoint %1 added.").arg(debugger.getWatchpoints().size()));
}

ToolResult AssistantTools::removeWatchpoint(const QJsonObject &arguments)
{
    Debugger &debugger = control.currentDebugger();
    int number = 0;
    if (!integer(arguments, QStringLiteral("number"), 0, number) || number < 1
        || number > static_cast<int>(debugger.getWatchpoints().size()))
        return ToolResult::failed(QStringLiteral("There is no watchpoint %1. Call list_breakpoints.")
            .arg(arguments.value(QStringLiteral("number")).toVariant().toString()));
    debugger.removeWatchpointAt(static_cast<size_t>(number - 1));
    control.breakpointsChanged();
    return ToolResult::ok(QStringLiteral("Removed watchpoint %1. The ones after it moved up a number.").arg(number));
}

ToolResult AssistantTools::reset()
{
    if (!control.resetGame()) return ToolResult::failed(QStringLiteral("The game wasn't reset."));
    return ToolResult::ok(QStringLiteral("The game was reset and is running from the boot ROM."));
}

void AssistantTools::pause()
{
    if (control.isPausedInDebugger())
    {
        report(ToolResult::ok(QStringLiteral("Already paused. %1.").arg(control.pauseDescription())));
        return;
    }
    waitForPause(QString());
    control.breakIn();
}

void AssistantTools::step(const QJsonObject &arguments)
{
    if (!control.isPausedInDebugger())
    {
        report(ToolResult::failed(QStringLiteral("Stepping needs the game paused in the debugger. Call pause first.")));
        return;
    }
    const QString kind = arguments.value(QStringLiteral("kind")).toString();
    if (kind != QStringLiteral("into") && kind != QStringLiteral("over") && kind != QStringLiteral("out")
        && kind != QStringLiteral("frame"))
    {
        report(ToolResult::failed(QStringLiteral("kind must be into, over, out or frame.")));
        return;
    }
    waitForPause(QString());
    if (kind == QStringLiteral("into")) control.stepInto();
    else if (kind == QStringLiteral("over")) control.stepOver();
    else if (kind == QStringLiteral("out")) control.stepOut();
    else control.stepFrame();
}

void AssistantTools::runTo(const QJsonObject &arguments)
{
    uint16_t target = 0;
    QString error;
    if (!address(arguments, QStringLiteral("address"), target, error))
    {
        report(ToolResult::failed(error));
        return;
    }
    waitForPause(QString());
    control.runTo(target);
}

void AssistantTools::pressButtons(const QJsonObject &arguments)
{
    if (control.isPausedInDebugger())
    {
        report(ToolResult::failed(QStringLiteral("The game is paused in the debugger. Call resume first.")));
        return;
    }
    int frames = 0;
    if (!integer(arguments, QStringLiteral("frames"), assistant_tools::DEFAULT_PRESS_FRAMES, frames)
        || frames < 1 || frames > assistant_tools::MAX_FRAMES)
    {
        report(ToolResult::failed(QStringLiteral("frames must be from 1 to %1.").arg(assistant_tools::MAX_FRAMES)));
        return;
    }
    const QJsonArray buttons = arguments.value(QStringLiteral("buttons")).toArray();
    std::array<bool, assistant_tools::BUTTON_COUNT> chosen{};
    for (const QJsonValue &button : buttons)
    {
        const QString name = button.toString().trimmed().toLower();
        const std::array<QString, assistant_tools::BUTTON_COUNT>::const_iterator buttonEntry =
            std::find(assistant_tools::BUTTON_NAMES.begin(), assistant_tools::BUTTON_NAMES.end(), name);
        if (buttonEntry == assistant_tools::BUTTON_NAMES.end())
        {
            report(ToolResult::failed(QStringLiteral("\"%1\" isn't a button. Use up, down, left, right, a, b, select "
                                                   "or start.").arg(button.toString())));
            return;
        }
        chosen[static_cast<size_t>(buttonEntry - assistant_tools::BUTTON_NAMES.begin())] = true;
    }
    if (buttons.isEmpty())
    {
        report(ToolResult::failed(QStringLiteral("No buttons were given.")));
        return;
    }

    held = chosen;
    Emulator *emulator = control.currentEmulator();
    for (size_t button = 0; button < held.size(); button++)
        if (held[button]) emulator->buttonPressed(static_cast<GBButton>(button));
    waitForFrames(frames, QStringLiteral("Held %1 for %2 frames, then let go.").arg(buttonList(buttons)).arg(frames));
}

void AssistantTools::waitFrames(const QJsonObject &arguments)
{
    if (control.isPausedInDebugger())
    {
        report(ToolResult::failed(QStringLiteral("The game is paused in the debugger. Call resume first.")));
        return;
    }
    int frames = 0;
    if (!integer(arguments, QStringLiteral("frames"), 0, frames) || frames < 1 || frames > assistant_tools::MAX_FRAMES)
    {
        report(ToolResult::failed(QStringLiteral("frames must be from 1 to %1.").arg(assistant_tools::MAX_FRAMES)));
        return;
    }
    waitForFrames(frames, QStringLiteral("Ran %1 frames.").arg(frames));
}
