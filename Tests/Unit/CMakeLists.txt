cmake_minimum_required(VERSION 3.20)

project(Rank8CoreUnitTests LANGUAGES CXX)

add_executable(rank8_core_contract_tests
    CoreContractsTests.cpp
    ../../Source/RANK8/Core/R8RideClock.cpp)

target_include_directories(rank8_core_contract_tests PRIVATE ../../Source/RANK8)
target_compile_features(rank8_core_contract_tests PRIVATE cxx_std_20)
set_target_properties(rank8_core_contract_tests PROPERTIES CXX_EXTENSIONS OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(rank8_core_contract_tests PRIVATE
        -Wall -Wextra -Wpedantic -Werror)
endif()

enable_testing()
add_test(NAME rank8_core_contracts COMMAND rank8_core_contract_tests)

# R8-014 golden runs: the authoritative F0 pipeline, engine-independent.
add_executable(rank8_golden_tests
    GoldenRunTests.cpp
    ../../Source/RANK8/Sim/R8RideSimulation.cpp
    ../../Source/RANK8/Core/R8RideClock.cpp
    ../../Source/RANK8/BullAI/R8BullPolicy.cpp
    ../../Source/RANK8/Rider/R8RiderController.cpp
    ../../Source/RANK8/Dynamics/R8Dynamics.cpp
    ../../Source/RANK8/Rules/R8RulesEvaluator.cpp)

target_include_directories(rank8_golden_tests PRIVATE ../../Source/RANK8)
target_compile_features(rank8_golden_tests PRIVATE cxx_std_20)
target_compile_definitions(rank8_golden_tests PRIVATE
    R8_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../GoldenRuns")
set_target_properties(rank8_golden_tests PROPERTIES CXX_EXTENSIONS OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(rank8_golden_tests PRIVATE
        -Wall -Wextra -Wpedantic -Werror)
endif()

add_test(NAME rank8_golden_runs COMMAND rank8_golden_tests)

# Balance sweep tool (not a test): Tools/balance_sweep.
add_executable(rank8_balance_sweep
    ../../Tools/balance_sweep/BalanceSweep.cpp
    ../../Source/RANK8/Sim/R8RideSimulation.cpp
    ../../Source/RANK8/Core/R8RideClock.cpp
    ../../Source/RANK8/BullAI/R8BullPolicy.cpp
    ../../Source/RANK8/Rider/R8RiderController.cpp
    ../../Source/RANK8/Dynamics/R8Dynamics.cpp
    ../../Source/RANK8/Rules/R8RulesEvaluator.cpp)
target_include_directories(rank8_balance_sweep PRIVATE ../../Source/RANK8)
target_compile_features(rank8_balance_sweep PRIVATE cxx_std_20)
set_target_properties(rank8_balance_sweep PROPERTIES CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(rank8_balance_sweep PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_test(NAME rank8_balance_targets COMMAND rank8_balance_sweep --check)
