cmake_minimum_required(VERSION 3.20)

project(Rank8CoreUnitTests LANGUAGES CXX)

set(R8_SIM_SOURCES
    ../../Source/RANK8/Sim/R8RideSimulation.cpp
    ../../Source/RANK8/Sim/R8ProfileLoader.cpp
    ../../Source/RANK8/Sim/R8BullBook.cpp
    ../../Source/RANK8/Sim/R8EventNight.cpp
    ../../Source/RANK8/Sim/R8ScriptedRider.cpp
    ../../Source/RANK8/Core/R8RideClock.cpp
    ../../Source/RANK8/BullAI/R8BullPolicy.cpp
    ../../Source/RANK8/Rider/R8RiderController.cpp
    ../../Source/RANK8/Dynamics/R8Dynamics.cpp
    ../../Source/RANK8/Rules/R8RulesEvaluator.cpp)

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

# Subsystem unit tests: BullPolicy FSM, 4-hoof contacts, mu*N drag, free-hand DQ, 100-pt scoring, JSON profiles.
add_executable(rank8_sim_subsystem_tests
    SimSubsystemTests.cpp
    ${R8_SIM_SOURCES})

target_include_directories(rank8_sim_subsystem_tests PRIVATE ../../Source/RANK8)
target_compile_features(rank8_sim_subsystem_tests PRIVATE cxx_std_20)
target_compile_definitions(rank8_sim_subsystem_tests PRIVATE
    R8_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../Data")
set_target_properties(rank8_sim_subsystem_tests PROPERTIES CXX_EXTENSIONS OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(rank8_sim_subsystem_tests PRIVATE
        -Wall -Wextra -Wpedantic -Werror)
endif()

add_test(NAME rank8_sim_subsystems COMMAND rank8_sim_subsystem_tests)

# R8-014 golden runs: the authoritative pipeline, engine-independent.
add_executable(rank8_golden_tests
    GoldenRunTests.cpp
    ${R8_SIM_SOURCES})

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

# Balance sweep tool: Tools/balance_sweep.
add_executable(rank8_balance_sweep
    ../../Tools/balance_sweep/BalanceSweep.cpp
    ${R8_SIM_SOURCES})
target_include_directories(rank8_balance_sweep PRIVATE ../../Source/RANK8)
target_compile_features(rank8_balance_sweep PRIVATE cxx_std_20)
target_compile_definitions(rank8_balance_sweep PRIVATE
    R8_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../Data")
set_target_properties(rank8_balance_sweep PROPERTIES CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(rank8_balance_sweep PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_test(NAME rank8_balance_targets COMMAND rank8_balance_sweep --check)

# Event Night: rival field, seeded draws, standings, short go (design §2.2).
add_executable(rank8_event_night_tests
    EventNightTests.cpp
    ${R8_SIM_SOURCES})
target_include_directories(rank8_event_night_tests PRIVATE ../../Source/RANK8)
target_compile_features(rank8_event_night_tests PRIVATE cxx_std_20)
target_compile_definitions(rank8_event_night_tests PRIVATE
    R8_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../Data")
set_target_properties(rank8_event_night_tests PROPERTIES CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(rank8_event_night_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_test(NAME rank8_event_night COMMAND rank8_event_night_tests)

# Score study tool: Tools/score_study (calibration of RANK8_STANDARD marks).
add_executable(rank8_score_study
    ../../Tools/score_study/ScoreStudy.cpp
    ${R8_SIM_SOURCES})
target_include_directories(rank8_score_study PRIVATE ../../Source/RANK8)
target_compile_features(rank8_score_study PRIVATE cxx_std_20)
target_compile_definitions(rank8_score_study PRIVATE
    R8_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../Data")
set_target_properties(rank8_score_study PROPERTIES CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(rank8_score_study PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

# Scoring v2: judge's card, spur rhythm, rider cap, live moment feed.
add_executable(rank8_scoring_tests
    ScoringTests.cpp
    ${R8_SIM_SOURCES})
target_include_directories(rank8_scoring_tests PRIVATE ../../Source/RANK8)
target_compile_features(rank8_scoring_tests PRIVATE cxx_std_20)
target_compile_definitions(rank8_scoring_tests PRIVATE
    R8_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../Data")
set_target_properties(rank8_scoring_tests PROPERTIES CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(rank8_scoring_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_test(NAME rank8_scoring COMMAND rank8_scoring_tests)

# Physics sanity suite (design doc 16.2): finiteness, bounds, monotonicity, symmetry, contact, grip loss.
add_executable(rank8_physics_sanity_tests
    PhysicsSanityTests.cpp
    ${R8_SIM_SOURCES})
target_include_directories(rank8_physics_sanity_tests PRIVATE ../../Source/RANK8)
target_compile_features(rank8_physics_sanity_tests PRIVATE cxx_std_20)
target_compile_definitions(rank8_physics_sanity_tests PRIVATE
    R8_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../Data")
set_target_properties(rank8_physics_sanity_tests PROPERTIES CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(rank8_physics_sanity_tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_test(NAME rank8_physics_sanity COMMAND rank8_physics_sanity_tests)
