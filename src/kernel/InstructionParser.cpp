#include "kernel/InstructionParser.h"

#include <cctype>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

class Parser
{
public:
    explicit Parser(const std::string &source)
        : source_(source)
    {
    }

    Program parse()
    {
        skipWhitespace();

        if (atEnd())
        {
            fail();
        }

        Program program;
        program.instructions = parseInstructionList(false);

        skipWhitespace();

        if (!atEnd() || program.instructions.empty())
        {
            fail();
        }

        return program;
    }

    std::vector<Instruction> parseInstructionList(bool insideFor)
    {
        std::vector<Instruction> instructions;

        skipWhitespace();

        while (!atEnd())
        {
            // The closing bracket belongs to parseFor().
            if (insideFor && source_[position_] == ']')
            {
                break;
            }

            instructions.push_back(parseInstruction());

            skipWhitespace();

            if (insideFor &&
                !atEnd() &&
                source_[position_] == ']')
            {
                break;
            }

            if (atEnd())
            {
                if (insideFor)
                {
                    // A FOR body is missing its closing bracket.
                    fail();
                }

                break;
            }

            expect(';');
            skipWhitespace();

            // Reject trailing semicolons.
            if (atEnd() ||
                (insideFor && source_[position_] == ']'))
            {
                fail();
            }
        }

        if (instructions.empty())
        {
            fail();
        }

        return instructions;
    }

private:
    Instruction parseInstruction()
    {
        ++instructionCount_;

        if (instructionCount_ > 50)
        {
            fail();
        }

        const std::string operation = parseIdentifier();

        if (operation == "DECLARE")
        {
            return Instruction{parseDeclare()};
        }

        if (operation == "ADD")
        {
            return Instruction{parseAdd()};
        }

        if (operation == "SUBTRACT")
        {
            return Instruction{parseSubtract()};
        }

        if (operation == "PRINT")
        {
            return Instruction{parsePrint()};
        }

        if (operation == "SLEEP")
        {
            return Instruction{parseSleep()};
        }

        if (operation == "READ")
        {
            return Instruction{parseRead()};
        }

        if (operation == "WRITE")
        {
            return Instruction{parseWrite()};
        }

        if (operation == "FOR")
        {
            return Instruction{parseFor()};
        }

        fail();
    }

    DeclareInstruction parseDeclare()
    {
        expect('(');

        const std::string variable = parseIdentifier();

        expect(',');

        const std::uint64_t value =
            parseDecimal(std::numeric_limits<std::uint16_t>::max());

        expect(')');

        return DeclareInstruction{
            variable,
            static_cast<std::uint16_t>(value)};
    }

    AddInstruction parseAdd()
    {
        expect('(');

        const std::string target = parseIdentifier();
        expect(',');

        const Operand lhs = parseOperand();
        expect(',');

        const Operand rhs = parseOperand();
        expect(')');

        return AddInstruction{
            target,
            lhs,
            rhs};
    }

    SubtractInstruction parseSubtract()
    {
        expect('(');

        const std::string target = parseIdentifier();
        expect(',');

        const Operand lhs = parseOperand();
        expect(',');

        const Operand rhs = parseOperand();
        expect(')');

        return SubtractInstruction{
            target,
            lhs,
            rhs};
    }

    PrintInstruction parsePrint()
        {
            expect('(');

            const std::string text = parseStringLiteral();

            skipWhitespace();

            std::optional<std::string> variable;

            if (!atEnd() && source_[position_] == '+')
            {
                ++position_;
                variable = parseIdentifier();
            }

            expect(')');

            return PrintInstruction{
                text,
                variable};
        }

        SleepInstruction parseSleep()
        {
            expect('(');

            const std::uint64_t ticks =
                parseDecimal(std::numeric_limits<std::uint8_t>::max());

            expect(')');

            return SleepInstruction{
                static_cast<std::uint8_t>(ticks)};
        }

        ReadInstruction parseRead()
        {
            expect('(');

            const std::string variable = parseIdentifier();

            expect(',');

            const std::uint64_t address = parseAddress();

            expect(')');

            return ReadInstruction{
                variable,
                address};
        }

        WriteInstruction parseWrite()
        {
            expect('(');

            const std::uint64_t address = parseAddress();

            expect(',');

            const Operand value = parseOperand();

            expect(')');

            return WriteInstruction{
                address,
                value};
        }

        ForInstruction parseFor()
        {
            expect('(');
            expect('[');

            if (nestingDepth_ >= 3)
            {
                fail();
            }

            ++nestingDepth_;

            std::vector<Instruction> body =
                parseInstructionList(true);

            --nestingDepth_;

            expect(']');
            expect(',');

            const std::uint64_t repeats =
                parseDecimal(std::numeric_limits<std::uint16_t>::max());

            expect(')');

            return ForInstruction{
                static_cast<std::uint16_t>(repeats),
                body};
        }

    Operand parseOperand()
    {
        skipWhitespace();

        if (atEnd())
        {
            fail();
        }

        if (std::isdigit(
                static_cast<unsigned char>(
                    source_[position_])) != 0)
        {
            const std::uint64_t value =
                parseDecimal(std::numeric_limits<std::uint16_t>::max());

            return Operand::literal(
                static_cast<std::uint16_t>(value));
        }

        return Operand::variable(parseIdentifier());
    }

    std::string parseStringLiteral()
    {
        skipWhitespace();

        if (atEnd() || source_[position_] != '"')
        {
            fail();
        }

        // Skip the opening quote.
        ++position_;

        std::string result;

        while (!atEnd())
        {
            const char current = source_[position_++];

            if (current == '"')
            {
                return result;
            }

            if (current == '\\')
            {
                if (atEnd())
                {
                    fail();
                }

                const char escaped = source_[position_++];

                if (escaped == '"')
                {
                    result += '"';
                }
                else if (escaped == '\\')
                {
                    result += '\\';
                }
                else
                {
                    // Only \" and \\ are currently supported.
                    fail();
                }
            }
            else
            {
                result += current;
            }
        }

        // The closing quote was missing.
        fail();
    }

    std::string parseIdentifier()
    {
        skipWhitespace();

        if (atEnd())
        {
            fail();
        }

        const unsigned char first =
            static_cast<unsigned char>(source_[position_]);

        if (std::isalpha(first) == 0 && source_[position_] != '_')
        {
            fail();
        }

        const std::size_t start = position_;
        ++position_;

        while (!atEnd())
        {
            const unsigned char current =
                static_cast<unsigned char>(source_[position_]);

            if (std::isalnum(current) == 0 &&
                source_[position_] != '_')
            {
                break;
            }

            ++position_;
        }

        return source_.substr(start, position_ - start);
    }

    std::uint64_t parseDecimal(std::uint64_t maximum)
    {
        skipWhitespace();

        if (atEnd() ||
            std::isdigit(
                static_cast<unsigned char>(source_[position_])) == 0)
        {
            fail();
        }

        std::uint64_t value = 0;

        while (!atEnd() &&
               std::isdigit(
                   static_cast<unsigned char>(source_[position_])) != 0)
        {
            const std::uint64_t digit =
                static_cast<std::uint64_t>(
                    source_[position_] - '0');

            if (value > (maximum - digit) / 10)
            {
                fail();
            }

            value = value * 10 + digit;
            ++position_;
        }

        return value;
    }

    std::uint64_t parseAddress()
    {
        skipWhitespace();

        if (position_ + 2 > source_.size() ||
            source_[position_] != '0' ||
            (source_[position_ + 1] != 'x' &&
            source_[position_ + 1] != 'X'))
        {
            fail();
        }

        position_ += 2;

        if (atEnd() ||
            std::isxdigit(
                static_cast<unsigned char>(
                    source_[position_])) == 0)
        {
            fail();
        }

        std::uint64_t value = 0;
        const std::uint64_t maximum =
            std::numeric_limits<std::uint64_t>::max();

        while (!atEnd() &&
            std::isxdigit(
                static_cast<unsigned char>(
                    source_[position_])) != 0)
        {
            const char character = source_[position_];
            std::uint64_t digit = 0;

            if (character >= '0' && character <= '9')
            {
                digit = static_cast<std::uint64_t>(
                    character - '0');
            }
            else if (character >= 'a' && character <= 'f')
            {
                digit = static_cast<std::uint64_t>(
                    character - 'a' + 10);
            }
            else
            {
                digit = static_cast<std::uint64_t>(
                    character - 'A' + 10);
            }

            if (value > (maximum - digit) / 16)
            {
                fail();
            }

            value = value * 16 + digit;
            ++position_;
        }

        return value;
    }

    void expect(char expected)
    {
        skipWhitespace();

        if (atEnd() || source_[position_] != expected)
        {
            fail();
        }

        ++position_;
    }

    void skipWhitespace()
    {
        while (!atEnd() &&
               std::isspace(
                   static_cast<unsigned char>(
                       source_[position_])) != 0)
        {
            ++position_;
        }
    }

    bool atEnd() const
    {
        return position_ >= source_.size();
    }

    [[noreturn]] void fail() const
    {
        throw std::invalid_argument("invalid command");
    }

    const std::string &source_;
    std::size_t position_ = 0;
    std::size_t instructionCount_ = 0;
    std::size_t nestingDepth_ = 0;
};

} // namespace

Program parseProgram(const std::string &source)
{
    return Parser(source).parse();
}