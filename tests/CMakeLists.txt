cmake_minimum_required(VERSION 3.13)
project(FastModelsPerfettoTraceTests)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Perfetto SDK
set(PERFETTO_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../perfetto/sdk")
if(NOT EXISTS "${PERFETTO_SDK_DIR}/perfetto.h")
  message(FATAL_ERROR "Perfetto SDK not found at ${PERFETTO_SDK_DIR}")
endif()

# Perfetto shared library
set(PERFETTO_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../sdk/lib")
set(PERFETTO_LIB "${PERFETTO_LIB_DIR}/libperfetto.so")
if(NOT EXISTS "${PERFETTO_LIB}")
  message(FATAL_ERROR "Perfetto shared library not found at ${PERFETTO_LIB}")
endif()

# ============================================================================
# Trace generator library
# ============================================================================
add_library(trace_test_utils
  common/trace_generator.cc
  common/trace_validator.cc
)

target_include_directories(trace_test_utils PUBLIC
  common
  ${PERFETTO_SDK_DIR}
)

target_link_libraries(trace_test_utils PUBLIC
  ${PERFETTO_LIB}
  pthread
  dl
)

# Suppress warnings from Perfetto amalgamated header
target_compile_options(trace_test_utils PRIVATE -Wno-unused-parameter)

# ============================================================================
# Unit tests
# ============================================================================

# Enable testing
enable_testing()

# Find GTest (optional, for unit tests)
find_package(GTest QUIET)

if(GTEST_FOUND)
  message(STATUS "GTest found, building unit tests")
  
  add_executable(test_trace_generator_unit
    unit/test_trace_generator_unit.cc
  )
  
  target_link_libraries(test_trace_generator_unit PRIVATE
    trace_test_utils
    GTest::GTest
    GTest::Main
  )
  
  add_test(NAME TraceGeneratorUnit COMMAND test_trace_generator_unit)
  
  add_executable(test_timebase_conversion_unit
    unit/test_timebase_conversion_unit.cc
  )
  
  target_link_libraries(test_timebase_conversion_unit PRIVATE
    GTest::GTest
    GTest::Main
  )
  
  target_include_directories(test_timebase_conversion_unit PRIVATE common)
  
  add_test(NAME TimebaseConversionUnit COMMAND test_timebase_conversion_unit)
else()
  message(WARNING "GTest not found - skipping unit tests")
endif()

# ============================================================================
# Scenario tests
# ============================================================================

add_executable(test_scenario_simple_instruction
  scenarios/test_scenario_simple_instruction.cc
)

target_link_libraries(test_scenario_simple_instruction PRIVATE
  trace_test_utils
)

add_test(NAME ScenarioSimpleInstruction COMMAND test_scenario_simple_instruction)

add_executable(test_scenario_instruction_heavy
  scenarios/test_scenario_instruction_heavy.cc
)

target_link_libraries(test_scenario_instruction_heavy PRIVATE
  trace_test_utils
)

add_test(NAME ScenarioInstructionHeavy COMMAND test_scenario_instruction_heavy)

add_executable(test_scenario_interrupt_handling
  scenarios/test_scenario_interrupt_handling.cc
)

target_link_libraries(test_scenario_interrupt_handling PRIVATE
  trace_test_utils
)

add_test(NAME ScenarioInterruptHandling COMMAND test_scenario_interrupt_handling)

add_executable(test_scenario_multi_core
  scenarios/test_scenario_multi_core.cc
)

target_link_libraries(test_scenario_multi_core PRIVATE
  trace_test_utils
)

add_test(NAME ScenarioMultiCore COMMAND test_scenario_multi_core)

add_executable(test_scenario_interleaved_sources
  scenarios/test_scenario_interleaved_sources.cc
)

target_link_libraries(test_scenario_interleaved_sources PRIVATE
  trace_test_utils
)

add_test(NAME ScenarioInterleaved COMMAND test_scenario_interleaved_sources)

# ============================================================================
# Custom targets
# ============================================================================

# Build and run all tests
add_custom_target(run_tests
  COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
  DEPENDS
    test_scenario_simple_instruction
    test_scenario_instruction_heavy
    test_scenario_interrupt_handling
    test_scenario_multi_core
    test_scenario_interleaved_sources
)

# Generate all test traces
add_custom_target(generate_test_traces
  COMMAND
    ./test_scenario_simple_instruction &&
    ./test_scenario_instruction_heavy &&
    ./test_scenario_interrupt_handling &&
    ./test_scenario_multi_core &&
    ./test_scenario_interleaved_sources
  DEPENDS
    test_scenario_simple_instruction
    test_scenario_instruction_heavy
    test_scenario_interrupt_handling
    test_scenario_multi_core
    test_scenario_interleaved_sources
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)

# Display summary
message(STATUS "")
message(STATUS "Trace Test Suite Configuration:")
message(STATUS "  Perfetto SDK:  ${PERFETTO_SDK_DIR}")
message(STATUS "  Perfetto Lib:  ${PERFETTO_LIB}")
message(STATUS "  Unit Tests:    ${GTEST_FOUND}")
message(STATUS "")
message(STATUS "Targets:")
message(STATUS "  make run_tests           - Build and run all tests")
message(STATUS "  make generate_test_traces - Generate all test trace files")
message(STATUS "")

