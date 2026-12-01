cmake_minimum_required(VERSION 3.16)
project(os-emulator VERSION 1.0 LANGUAGES CXX)

find_package(Threads REQUIRED)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Kernel, config, and the pure report formatters; no console I/O. Shared by the CLI and checks.
add_library(emulator_core STATIC
  src/config/Config.cpp
  src/kernel/Instruction.cpp
  src/kernel/MemoryManager.cpp
  src/kernel/Process.cpp
  src/shell/MemoryReport.cpp
  src/shell/ProcessReport.cpp
  src/shell/ProcessSmi.cpp
  src/kernel/Scheduler.cpp
  src/kernel/TickTimer.cpp
  src/kernel/InstructionParser.cpp
)
target_include_directories(emulator_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(emulator_core PUBLIC Threads::Threads)
if(WIN32)
  # timeBeginPeriod: TickTimer's fallback when no high-resolution timer exists.
  target_link_libraries(emulator_core PUBLIC winmm)
endif()

add_executable(os-emulator
  src/main.cpp
  src/shell/CommandHandler.cpp
  src/shell/AsciiArt.cpp
)
target_link_libraries(os-emulator PRIVATE emulator_core)

include(CTest)
if(BUILD_TESTING)
  add_executable(scheduler-report-check
    checks/shell/SchedulerReportCheck.cpp
    src/shell/CommandHandler.cpp
    src/shell/AsciiArt.cpp
  )
  target_link_libraries(scheduler-report-check PRIVATE emulator_core)
  add_executable(process-smi-check checks/shell/ProcessSmiCheck.cpp)
  target_link_libraries(process-smi-check PRIVATE emulator_core)
  add_test(NAME process-smi COMMAND process-smi-check)
  set_tests_properties(process-smi PROPERTIES TIMEOUT 60)
  add_executable(process-screen-check
    checks/shell/ProcessScreenCheck.cpp
    src/shell/CommandHandler.cpp
    src/shell/AsciiArt.cpp
  )
  target_link_libraries(process-screen-check PRIVATE emulator_core)
  add_executable(scheduler-quantum-check checks/kernel/SchedulerQuantumCheck.cpp)
  target_link_libraries(scheduler-quantum-check PRIVATE emulator_core)
  add_test(NAME scheduler-quantum COMMAND scheduler-quantum-check)
  set_tests_properties(scheduler-quantum PROPERTIES TIMEOUT 60)
  add_executable(scheduler-generation-check checks/kernel/SchedulerGenerationCheck.cpp)
  target_link_libraries(scheduler-generation-check PRIVATE emulator_core)
  add_test(NAME scheduler-generation COMMAND scheduler-generation-check)
  set_tests_properties(scheduler-generation PROPERTIES TIMEOUT 180)
  file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/report-check)
  file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/report-check/config.txt
    "num-cpu 8\nscheduler \"rr\"\nquantum-cycles 1\nbatch-process-freq 1\nmin-ins 100\nmax-ins 100\ndelay-per-exec 0\nmax-overall-mem 1024\nmem-per-frame 64\nmin-mem-per-proc 256\nmax-mem-per-proc 1024\n")
  add_test(NAME scheduler-report COMMAND scheduler-report-check)
  set_tests_properties(scheduler-report PROPERTIES
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/report-check
  )
  add_executable(config-check checks/config/ConfigCheck.cpp)
  target_link_libraries(config-check PRIVATE emulator_core)
  # Loads the shipped config.txt so a bad sample config fails the build's checks.
  target_compile_definitions(config-check PRIVATE SOURCE_CONFIG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/config.txt")
  add_test(NAME config COMMAND config-check)
  set_tests_properties(config PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
  add_executable(memory-manager-check checks/kernel/MemoryManagerCheck.cpp)
  target_link_libraries(memory-manager-check PRIVATE emulator_core)
  add_test(NAME memory-manager COMMAND memory-manager-check)
  set_tests_properties(memory-manager PROPERTIES TIMEOUT 60)
  add_executable(symbol-table-check checks/kernel/SymbolTableCheck.cpp)
  target_link_libraries(symbol-table-check PRIVATE emulator_core)
  add_test(NAME symbol-table COMMAND symbol-table-check)
  set_tests_properties(symbol-table PROPERTIES TIMEOUT 60)
  add_executable(read-write-check checks/kernel/ReadWriteCheck.cpp)
  target_link_libraries(read-write-check PRIVATE emulator_core)
  add_test(NAME read-write COMMAND read-write-check)
  set_tests_properties(read-write PROPERTIES TIMEOUT 60)
  add_executable(memory-violation-check checks/kernel/MemoryViolationCheck.cpp)
  target_link_libraries(memory-violation-check PRIVATE emulator_core)
  add_test(NAME memory-violation COMMAND memory-violation-check)
  set_tests_properties(memory-violation PROPERTIES TIMEOUT 60)
  add_executable(memory-report-check checks/shell/MemoryReportCheck.cpp)
  target_link_libraries(memory-report-check PRIVATE emulator_core)
  add_test(NAME memory-report COMMAND memory-report-check)
  set_tests_properties(memory-report PROPERTIES TIMEOUT 60)
  add_test(NAME process-screen COMMAND process-screen-check)
  set_tests_properties(process-screen PROPERTIES
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/report-check
    TIMEOUT 45
  )
endif()

# Compiler-specific warning flags
set(warning_targets emulator_core os-emulator)
if(BUILD_TESTING)
  list(APPEND warning_targets scheduler-report-check process-smi-check process-screen-check scheduler-quantum-check scheduler-generation-check memory-manager-check symbol-table-check read-write-check memory-violation-check memory-report-check config-check instruction-parser-check)
  add_executable(instruction-parser-check
    checks/kernel/InstructionParserCheck.cpp
  )
  target_link_libraries(instruction-parser-check PRIVATE emulator_core)
  add_test(NAME instruction-parser COMMAND instruction-parser-check)
endif()
foreach(target ${warning_targets})
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra)
  endif()
endforeach()

# Build + run in one step: cmake --build build --target run
# Run from the source dir so config.txt, logs/, and csopesy-log.txt resolve there.
add_custom_target(run
  COMMAND $<TARGET_FILE:os-emulator>
  DEPENDS os-emulator
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  USES_TERMINAL
  COMMENT "Build and run os-emulator"
)
