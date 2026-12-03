#include "Debugger/BreakCondition.hpp"
#include "Core/Emulator.hpp"
#include <cctype>

// The names a condition can use, and what Step::value is for each
enum Name : uint32_t
{
    A, F, B, C, D, E, H, L, AF, BC, DE, HL, SP, PC,
    ZF, NF, HF, CF, IME, VALUE, ADDRESS,
    NAME_COUNT,
};
static const char *const NAMES[NAME_COUNT] =
{
    "a", "f", "b", "c", "d", "e", "h", "l", "af", "bc", "de", "hl", "sp", "pc",
    "zf", "nf", "hf", "cf", "ime", "value", "address",
};

// Recursive descent, from the loosest operator to the tightest:
//   or         := and ('||' and)*
//   and        := comparison ('&&' comparison)*
//   comparison := operand (('==' | '=' | '!=' | '<' | '<=' | '>' | '>=') operand)?
//   operand    := '!' operand | '(' or ')' | '[' or ']' | number | name
class BreakConditionParser
{
    private:
        const std::string &text;
        bool allowAccess;
        size_t position = 0;
        std::vector<BreakCondition::Step> &steps;
        std::string error;

        void skipSpaces()
        {
            while (position < text.size() && std::isspace(static_cast<unsigned char>(text[position]))) position++;
        }

        // Takes a symbol if it is next
        bool take(const char *symbol)
        {
            skipSpaces();
            const std::string expected(symbol);
            if (text.compare(position, expected.size(), expected) != 0) return false;
            position += expected.size();
            return true;
        }

        bool fail(const std::string &message)
        {
            if (error.empty()) error = message;
            return false;
        }

        void emit(BreakCondition::Operation operation, uint32_t value = 0)
        {
            steps.push_back({operation, value});
        }

        bool parseNumber()
        {
            int base = 10;
            if (take("$")) base = 16;
            else if (text.compare(position, 2, "0x") == 0 || text.compare(position, 2, "0X") == 0)
            {
                position += 2;
                base = 16;
            }
            const size_t start = position;
            uint32_t value = 0;
            while (position < text.size() && std::isxdigit(static_cast<unsigned char>(text[position])))
            {
                const char digit = static_cast<char>(std::tolower(static_cast<unsigned char>(text[position])));
                if (base == 10 && !std::isdigit(static_cast<unsigned char>(digit))) break;
                value = value * static_cast<uint32_t>(base) + static_cast<uint32_t>(std::isdigit(digit) ? digit - '0' : digit - 'a' + 10);
                if (value > 0xFFFF) return fail("A number is bigger than $FFFF");
                position++;
            }
            if (position == start) return fail("A number has no digits");
            emit(BreakCondition::Operation::Number, value);
            return true;
        }

        bool parseName()
        {
            const size_t start = position;
            while (position < text.size() && std::isalpha(static_cast<unsigned char>(text[position]))) position++;
            std::string name = text.substr(start, position - start);
            for (char &character : name) character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
            for (uint32_t nameIndex = 0; nameIndex < NAME_COUNT; nameIndex++)
            {
                if (name != NAMES[nameIndex]) continue;
                if ((nameIndex == VALUE || nameIndex == ADDRESS) && !allowAccess)
                    return fail("\"" + name + "\" can only be used by a watchpoint");
                emit(BreakCondition::Operation::Register, nameIndex);
                return true;
            }
            return fail("\"" + text.substr(start, position - start) + "\" isn't a register or flag");
        }

        bool parseOperand()
        {
            skipSpaces();
            if (position >= text.size()) return fail("The condition ends too early");
            if (take("!"))
            {
                if (!parseOperand()) return false;
                emit(BreakCondition::Operation::Not);
                return true;
            }
            if (take("("))
            {
                if (!parseOr()) return false;
                return take(")") || fail("A ( has no )");
            }
            if (take("["))
            {
                if (!parseOr()) return false;
                emit(BreakCondition::Operation::Read);
                return take("]") || fail("A [ has no ]");
            }
            const char next = text[position];
            if (next == '$' || std::isdigit(static_cast<unsigned char>(next))) return parseNumber();
            if (std::isalpha(static_cast<unsigned char>(next))) return parseName();
            return fail(std::string("Unexpected \"") + next + "\"");
        }

        bool parseComparison()
        {
            if (!parseOperand()) return false;
            // Longer symbols first, so "<=" isn't read as "<"
            static const char *const SYMBOLS[] = {"==", "!=", "<=", ">=", "<", ">", "="};
            static const BreakCondition::Operation OPERATIONS[] =
            {
                BreakCondition::Operation::Equal, BreakCondition::Operation::NotEqual, BreakCondition::Operation::LessEqual,
                BreakCondition::Operation::GreaterEqual, BreakCondition::Operation::Less, BreakCondition::Operation::Greater,
                BreakCondition::Operation::Equal,
            };
            for (size_t symbolIndex = 0; symbolIndex < sizeof(SYMBOLS) / sizeof(SYMBOLS[0]); symbolIndex++)
            {
                if (!take(SYMBOLS[symbolIndex])) continue;
                if (!parseOperand()) return false;
                emit(OPERATIONS[symbolIndex]);
                return true;
            }
            return true;
        }

        bool parseAnd()
        {
            if (!parseComparison()) return false;
            while (take("&&"))
            {
                if (!parseComparison()) return false;
                emit(BreakCondition::Operation::And);
            }
            return true;
        }

        bool parseOr()
        {
            if (!parseAnd()) return false;
            while (take("||"))
            {
                if (!parseAnd()) return false;
                emit(BreakCondition::Operation::Or);
            }
            return true;
        }

    public:
        BreakConditionParser(const std::string &text, bool allowAccess, std::vector<BreakCondition::Step> &steps) :
            text(text), allowAccess(allowAccess), steps(steps)
        {}

        bool parse(std::string &message)
        {
            skipSpaces();
            if (position == text.size()) return true; // Empty: always holds
            const bool parsedWhole = parseOr();
            skipSpaces();
            if (parsedWhole && position != text.size()) fail("Unexpected \"" + text.substr(position) + "\"");
            message = error;
            return error.empty();
        }
};

bool BreakCondition::parse(const std::string &text, bool allowAccess, BreakCondition &condition, std::string &error)
{
    BreakCondition parsedCondition;
    BreakConditionParser parser(text, allowAccess, parsedCondition.steps);
    if (!parser.parse(error)) return false;
    parsedCondition.source = text;
    condition = parsedCondition;
    return true;
}

bool BreakCondition::evaluate(const Emulator &emulator, const WatchedAccess &access) const
{
    if (steps.empty()) return true;
    const CPUState state = emulator.getCPUState();
    std::vector<uint32_t> stack;
    stack.reserve(steps.size());
    for (const Step &step : steps)
    {
        switch (step.operation)
        {
            case Operation::Number:
                stack.push_back(step.value);
                continue;
            case Operation::Register:
            {
                uint32_t value = 0;
                switch (step.value)
                {
                    case A: value = state.registerA; break;
                    case F: value = state.registerF; break;
                    case B: value = state.registerB; break;
                    case C: value = state.registerC; break;
                    case D: value = state.registerD; break;
                    case E: value = state.registerE; break;
                    case H: value = state.registerH; break;
                    case L: value = state.registerL; break;
                    case AF: value = static_cast<uint32_t>(state.registerA << 8 | state.registerF); break;
                    case BC: value = static_cast<uint32_t>(state.registerB << 8 | state.registerC); break;
                    case DE: value = static_cast<uint32_t>(state.registerD << 8 | state.registerE); break;
                    case HL: value = static_cast<uint32_t>(state.registerH << 8 | state.registerL); break;
                    case SP: value = state.sp; break;
                    case PC: value = state.pc; break;
                    // F's bits 7 to 4: Z, N, H and C
                    case ZF: value = (state.registerF >> 7) & 1; break;
                    case NF: value = (state.registerF >> 6) & 1; break;
                    case HF: value = (state.registerF >> 5) & 1; break;
                    case CF: value = (state.registerF >> 4) & 1; break;
                    case IME: value = state.ime ? 1 : 0; break;
                    case VALUE: value = access.value; break;
                    case ADDRESS: value = access.address; break;
                }
                stack.push_back(value);
                continue;
            }
            case Operation::Read:
                stack.back() = emulator.peek(static_cast<uint16_t>(stack.back()));
                continue;
            case Operation::Not:
                stack.back() = stack.back() == 0 ? 1 : 0;
                continue;
            default:
                break;
        }

        const uint32_t right = stack.back();
        stack.pop_back();
        const uint32_t left = stack.back();
        bool result = false;
        switch (step.operation)
        {
            case Operation::Equal: result = left == right; break;
            case Operation::NotEqual: result = left != right; break;
            case Operation::Less: result = left < right; break;
            case Operation::LessEqual: result = left <= right; break;
            case Operation::Greater: result = left > right; break;
            case Operation::GreaterEqual: result = left >= right; break;
            case Operation::And: result = left != 0 && right != 0; break;
            case Operation::Or: result = left != 0 || right != 0; break;
            default: break;
        }
        stack.back() = result ? 1 : 0;
    }
    return stack.back() != 0;
}
