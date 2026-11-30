#include "config/Config.h"
#include "kernel/Scheduler.h"

#include "../FlatMemory.h"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

namespace
{
void check(bool condition, const char *message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

Instruction read(const std::string &variable, std::uint64_t address)
{
    return Instruction{ReadInstruction{variable, address}};
}

Instruction write(std::uint64_t address, Operand value)
{
    return Instruction{WriteInstruction{address, std::move(value)}};
}

Instruction print(const std::string &text)
{
    return Instruction{PrintInstruction{text, std::nullopt}};
}

/** An out-of-range WRITE stops the process where it stands and records when and where. */
void checkWriteTerminatesProcess()
{
    FlatMemory memory(256);
    Process process(1, "bad", Program{{print("before"), write(0x100, Operand::literal(1)), print("after")}});

    const auto start = std::chrono::system_clock::now();
    check(process.step(memory) == StepOutcome::EXECUTED, "The PRINT before the violation should run");
    check(!process.violation(), "A process that has not faulted has no violation");
    check(process.step(memory) == StepOutcome::TERMINATED, "An out-of-range WRITE must terminate the process");
    const auto end = std::chrono::system_clock::now();

    check(process.state() == ProcessState::TERMINATED, "A violating process must be TERMINATED");
    check(!process.isFinished(), "A violation is not a normal finish");
    check(process.violation().has_value(), "A terminated process must record its violation");
    check(process.violation()->address == 0x100, "The violation must carry the offending address");
    check(process.violation()->at >= start && process.violation()->at <= end,
          "The violation must carry the time it happened");

    // Terminated for good: no more instructions, same violation.
    check(process.step(memory) == StepOutcome::TERMINATED, "A terminated process must stay terminated");
    check(process.logs() == std::vector<std::string>{"before"}, "A terminated process must not run again");
    check(process.violation()->address == 0x100, "A terminated process must keep its violation");
}

/** READ is checked the same way, and a 2-byte access straddling the end is out of range. */
void checkReadAndStraddlingAccess()
{
    FlatMemory memory(256);
    Process reader(2, "reader", Program{{read("x", 0xFFFF)}});
    check(reader.step(memory) == StepOutcome::TERMINATED, "An out-of-range READ must terminate the process");
    check(reader.violation() && reader.violation()->address == 0xFFFF, "READ must report its address");

    Process straddler(3, "straddler", Program{{write(0xFF, Operand::literal(7))}});
    check(straddler.step(memory) == StepOutcome::TERMINATED,
          "A WRITE whose second byte is past the end must terminate the process");
    check(straddler.violation() && straddler.violation()->address == 0xFF,
          "The violation must report the address given, not a rounded one");

    Process edge(4, "edge", Program{{write(0xFE, Operand::literal(7)), print("ok")}});
    check(edge.step(memory) == StepOutcome::EXECUTED, "The last valid address must not fault");
    check(!edge.violation(), "A valid access must not record a violation");
}

Config smallConfig()
{
    Config config;
    config.numCpu = 1;
    config.scheduler = SchedulerType::FCFS;
    config.maxOverallMem = 256;
    config.memPerFrame = 64;
    config.minMemPerProc = 256;
    config.maxMemPerProc = 256;
    return config;
}

template <typename Predicate>
bool waitFor(Scheduler &scheduler, Predicate done)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (std::chrono::steady_clock::now() < deadline)
    {
        if (done(scheduler.snapshot()))
        {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
}

/** A violation under the scheduler frees the process's frames and its core. */
void checkSchedulerFreesFramesAndCore()
{
    Scheduler scheduler;
    scheduler.start(smallConfig());
    scheduler.submitProcess(std::make_unique<Process>(
        1, "bad", Program{{write(0x80, Operand::literal(9)), read("x", 0x1000), print("never")}}));

    check(waitFor(scheduler,
                  [](const std::vector<ProcessView> &views) {
                      return views.front().state == ProcessState::TERMINATED;
                  }),
          "The violating process was never terminated");
    const SystemSnapshot system = scheduler.systemSnapshot();
    scheduler.stop();

    const ProcessView &bad = system.processes.front();
    check(bad.violation && bad.violation->address == 0x1000, "The snapshot must expose the violation");
    check(!bad.core, "A terminated process must not hold a core");
    check(bad.memoryBytes == 0 && bad.residentBytes == 0, "A terminated process must not hold memory");
    check(system.memory.usedFrames == 0 && system.memory.usedBytes == 0,
          "A terminated process's frames must be freed");
    check(bad.logs.empty(), "Instructions after the violation must not run");
}

/** The violator stops; the core and frames go on to the next process. */
void checkOtherProcessesKeepRunning()
{
    Program tail;
    for (int i = 0; i < 30; ++i)
    {
        tail.instructions.push_back(print("tick"));
    }

    Scheduler scheduler;
    scheduler.start(smallConfig()); // One core: "good" can only run if "bad" released it.
    scheduler.submitProcess(std::make_unique<Process>(1, "bad", Program{{write(0x400, Operand::literal(1))}}));
    scheduler.submitProcess(std::make_unique<Process>(2, "good", tail));

    check(waitFor(scheduler,
                  [](const std::vector<ProcessView> &views) {
                      return views.size() == 2 && views[1].state == ProcessState::FINISHED;
                  }),
          "The other process did not finish after a violation");
    const SystemSnapshot system = scheduler.systemSnapshot();
    scheduler.stop();

    check(system.processes[0].state == ProcessState::TERMINATED, "The violator must stay terminated");
    check(system.processes[1].logs.size() == 30, "The other process must run every instruction");
    check(system.memory.usedBytes == 0, "No frames may leak");
}
} // namespace

int main()
{
    try
    {
        checkWriteTerminatesProcess();
        checkReadAndStraddlingAccess();
        checkSchedulerFreesFramesAndCore();
        checkOtherProcessesKeepRunning();
        std::cout << "Memory violation checks passed.\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << "\n";
        return 1;
    }
}
