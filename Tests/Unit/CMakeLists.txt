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
