#pragma once

#include <sstream>
#include <string>

class Emulator;

/**
 * @brief The console: reads main-menu commands and runs the process screens.
 *
 * Owns no state of its own; every command acts on the borrowed Emulator.
 */
class CommandHandler
{
public:
    /**
     * @brief Binds the console to an emulator.
     *
     * @param emulator the emulator to drive; must outlive this handler
     */
    explicit CommandHandler(Emulator &emulator);

    /**
     * @brief Runs the main menu until `exit` or end of input.
     */
    void run();

private:
    /** @brief Prints the CSOPESY ASCII art and the developer banner. */
    void printHeader();

    /**
     * @brief Runs the nested `root:\>` loop for an attached process screen.
     *
     * Accepts only `process-smi` and `exit`. Holds no scheduler lock while
     * waiting for input, so the process keeps executing. `exit` and end of
     * input both detach to the main menu without touching the process.
     *
     * @param name the attached process
     */
    void runProcessScreen(const std::string &name);

    /** @brief Clears the terminal with the platform's clear command. */
    void clearScreen();

    /**
     * @brief Routes one main-menu command to its handler.
     *
     * Only `initialize` and `exit` are accepted before initialization.
     * `process-smi` and `vmstat` print the memory summaries; inside a process
     * screen `process-smi` means the per-process view instead.
     *
     * @param command the first word the user typed
     * @param arguments the remaining words
     */
    void dispatch(const std::string &command, std::istringstream &arguments);

    /** @brief Prints a background generation failure once, before the next command. */
    void reportGenerationFailure();

    /** @brief `initialize`: loads config.txt and starts the scheduler. */
    void initializeSystem();

    /**
     * @brief `screen`: routes -ls, -s, -c, and -r, or prints usage.
     *
     * @param arguments the words after `screen`
     */
    void handleScreen(std::istringstream &arguments);

    /**
     * @brief `screen -s <name> <size>`: creates the process and attaches to it.
     *
     * A missing or non-numeric size prints usage; a size that is not a power
     * of 2 in [64, 65536] prints `invalid memory allocation`.
     *
     * @param arguments the words after `-s`; a name and a memory size in bytes
     */
    void createAndAttach(std::istringstream &arguments);

    /**
     * @brief Creates a process from user-provided instructions and attaches to it.
     *
     * Expected format:
     * screen -c <name> <size> "<instructions>"
     *
     * @param arguments everything after the -c subcommand
     */
    void createCustomAndAttach(std::istringstream &arguments);

    /**
     * @brief `screen -r <name>`: attaches to an existing unfinished process.
     *
     * A process shut down by a memory access violation is not attached; the
     * message says when and at which address it faulted. A missing or finished
     * process prints `Process <name> not found.`
     *
     * @param arguments the words after `-r`; exactly one name is expected
     */
    void reattach(std::istringstream &arguments);

    /** @brief `scheduler-start`: turns on dummy process generation. */
    void startGeneration();

    /** @brief `scheduler-stop`: turns off generation; existing processes keep running. */
    void stopGeneration();

    /** @brief `report-util`: writes the current report to csopesy-log.txt. */
    void saveReport();

    /**
     * @brief Builds the report for the scheduler's current state.
     *
     * @return the screen -ls / report-util text
     */
    std::string currentReport() const;

    /**
     * @brief Checks that the user typed nothing after the expected words.
     *
     * @param arguments the remaining words; consumed by the check
     * @return true if no words are left
     */
    static bool hasNoMoreWords(std::istringstream &arguments);

    Emulator &emulator; /**< The emulator every command acts on. */
};
