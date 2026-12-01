#include "kernel/InstructionParser.h"

#include <iostream>
#include <stdexcept>
#include <string>
#include <variant>

namespace
{

void check(bool condition, const char *message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

void checkRejected(const std::string &source, const char *message)
{
    try
    {
        static_cast<void>(parseProgram(source));
    }
    catch (const std::invalid_argument &)
    {
        return;
    }

    throw std::runtime_error(message);
}

} // namespace

int main()
{
    try
    {
        // Required sample structure.
        const Program sample = parseProgram(
            R"(DECLARE(x, 10); ADD(result, x, 5); PRINT("Result: " + result))");

        check(sample.instructionCount() == 3,
              "Sample should contain three instructions");

        check(std::holds_alternative<DeclareInstruction>(
                  sample.instructions[0].payload),
              "First instruction should be DECLARE");

        check(std::holds_alternative<AddInstruction>(
                  sample.instructions[1].payload),
              "Second instruction should be ADD");

        check(std::holds_alternative<PrintInstruction>(
                  sample.instructions[2].payload),
              "Third instruction should be PRINT");

        const auto &declaration =
            std::get<DeclareInstruction>(
                sample.instructions[0].payload);

        check(declaration.name == "x" &&
                  declaration.value == 10,
              "DECLARE was parsed incorrectly");

        const auto &addition =
            std::get<AddInstruction>(
                sample.instructions[1].payload);

        check(addition.target == "result",
              "ADD target was parsed incorrectly");

        check(!addition.lhs.isLiteral() &&
                  addition.lhs.variableName() == "x",
              "ADD variable operand was parsed incorrectly");

        check(addition.rhs.isLiteral() &&
                  addition.rhs.literalValue() == 5,
              "ADD literal operand was parsed incorrectly");

        const auto &print =
            std::get<PrintInstruction>(
                sample.instructions[2].payload);

        check(print.text == "Result: ",
              "PRINT text was parsed incorrectly");

        check(print.variable.has_value() &&
                  *print.variable == "result",
              "PRINT variable was parsed incorrectly");

        // Remaining instruction types
        const Program remaining = parseProgram(
            R"(SUBTRACT(x, 20, 5); SLEEP(10); READ(value, 0x100); WRITE(0x102, value); FOR([ADD(x, x, 1); PRINT("x: " + x)], 2))");

        check(remaining.instructionCount() == 7,
              "FOR and its body should count as instructions");

        check(std::holds_alternative<SubtractInstruction>(
                  remaining.instructions[0].payload),
              "SUBTRACT was not parsed");

        check(std::holds_alternative<SleepInstruction>(
                  remaining.instructions[1].payload),
              "SLEEP was not parsed");

        check(std::holds_alternative<ReadInstruction>(
                  remaining.instructions[2].payload),
              "READ was not parsed");

        check(std::holds_alternative<WriteInstruction>(
                  remaining.instructions[3].payload),
              "WRITE was not parsed");

        check(std::holds_alternative<ForInstruction>(
                  remaining.instructions[4].payload),
              "FOR was not parsed");

        const auto &read =
            std::get<ReadInstruction>(
                remaining.instructions[2].payload);

        check(read.variable == "value" &&
                  read.address == 0x100,
              "READ was parsed incorrectly");

        const auto &write =
            std::get<WriteInstruction>(
                remaining.instructions[3].payload);

        check(write.address == 0x102 &&
                  !write.value.isLiteral() &&
                  write.value.variableName() == "value",
              "WRITE was parsed incorrectly");

        const auto &loop =
            std::get<ForInstruction>(
                remaining.instructions[4].payload);

        check(loop.repeats == 2 &&
                  loop.body.size() == 2,
              "FOR body or repeat count was parsed incorrectly");

        // Escaped quotation marks inside PRINT
        const Program escaped =
            parseProgram(R"(PRINT("He said \"hello\""))");

        const auto &escapedPrint =
            std::get<PrintInstruction>(
                escaped.instructions[0].payload);

        check(escapedPrint.text == "He said \"hello\"",
              "Escaped quotes were parsed incorrectly");

        // Exactly 50 instructions must be accepted
        std::string fifty;
        for (int index = 0; index < 50; ++index)
        {
            if (!fifty.empty())
            {
                fifty += ";";
            }

            fifty += "PRINT(\"test\")";
        }

        check(parseProgram(fifty).instructionCount() == 50,
              "Exactly 50 instructions should be accepted");

        // More than 50 must be rejected
        checkRejected(
            fifty + ";PRINT(\"extra\")",
            "More than 50 instructions should be rejected");

        // General invalid syntax
        checkRejected("", "An empty program should be rejected");
        checkRejected("   ", "Whitespace-only input should be rejected");
        checkRejected("UNKNOWN(x)", "Unknown instructions should be rejected");
        checkRejected("DECLARE(x)", "Incomplete DECLARE should be rejected");
        checkRejected("ADD(x, 1)", "Incomplete ADD should be rejected");
        checkRejected("PRINT(test)", "Unquoted PRINT text should be rejected");
        checkRejected("SLEEP(256)", "SLEEP above uint8 should be rejected");
        checkRejected("READ(x, 100)", "A non-hex address should be rejected");
        checkRejected("DECLARE(x, 1);",
                      "A trailing semicolon should be rejected");
        checkRejected("FOR([], 2)",
                      "An empty FOR body should be rejected");
        checkRejected(
            R"(FOR([FOR([FOR([FOR([PRINT("x")], 1)], 1)], 1)], 1))",
            "FOR nesting deeper than three should be rejected");

        std::cout << "Instruction parser checks passed.\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << "\n";
        return 1;
    }
}