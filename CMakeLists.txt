cmake_minimum_required(VERSION 3.10)
project(MTIPerfettoPlugin VERSION 1.0)

# Perfetto SDK requires C++17 (for std::optional support)
# MTI requires C++14 minimum compatibility, but we use C++17 when Perfetto is available
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC -Wall")

# Find required packages
find_package(RapidJSON REQUIRED)

# Perfetto SDK for trace generation
set(PERFETTO_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/sdk" CACHE PATH "Perfetto SDK directory")
if(NOT EXISTS "${PERFETTO_SDK_DIR}/perfetto.h")
    message(WARNING "Perfetto SDK not found at ${PERFETTO_SDK_DIR}/perfetto.h")
    message(WARNING "Phase 2b (Perfetto event emission) will not be available")
else()
    message(STATUS "Found Perfetto SDK at ${PERFETTO_SDK_DIR}")
endif()

# ARM Fast Models SDK is required for MTI plugin
set(FM_INSTALL_DIR "" CACHE PATH "ARM Fast Models installation directory (REQUIRED)")

# Verify MTI SDK is available
if(NOT FM_INSTALL_DIR)
    message(FATAL_ERROR "FM_INSTALL_DIR must be set to ARM Fast Models installation directory")
endif()

if(NOT EXISTS "${FM_INSTALL_DIR}/include/fmruntime/MTI/ModelTraceInterface.h")
    message(FATAL_ERROR "Cannot find MTI headers in ${FM_INSTALL_DIR}/include/fmruntime/MTI/")
endif()

# Include directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR})
include_directories(${RAPIDJSON_INCLUDE_DIRS})
include_directories(${PERFETTO_SDK_DIR})
include_directories(${FM_INSTALL_DIR}/include/fmruntime)
include_directories(${FM_INSTALL_DIR}/include/fmruntime/eslapi)

# Link directories
link_directories(${FM_INSTALL_DIR}/lib)
link_directories(${PERFETTO_SDK_DIR}/lib)

# Core plugin library (without MTI dependencies for unit testing)
add_library(mti_perfetto_core
    ${PERFETTO_SDK_DIR}/perfetto.cc
    PerfettoCategories.cpp
    PerfettoCategories.h
    TraceSourceConfig.cpp
    TraceSourceConfig.h
    MTIPerfettoPlugin.cpp
    MTIPerfettoPlugin.h
    MTIPerfettoTrackManager.cpp
    MTIPerfettoTrackManager.h
    TimebaseConfig.h
    TraceEventCallback.cpp
    TraceEventCallback.h
)

target_include_directories(mti_perfetto_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${RAPIDJSON_INCLUDE_DIRS}
)

# Main plugin dynamic library (requires MTI SDK)
add_library(MTIPerfettoPlugin SHARED
    MTIPerfettoPluginEntry_simple.cpp
    MTICorePlugin.cpp
)

target_link_libraries(MTIPerfettoPlugin
    mti_perfetto_core
    pthread
)

# Set compiler flags for plugin
target_compile_options(MTIPerfettoPlugin PRIVATE -fPIC -shared)

# Set output directory and naming
set_target_properties(MTIPerfettoPlugin PROPERTIES
    OUTPUT_NAME perfetto_trace
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
    PREFIX "lib"
    SUFFIX ".so"
)

message(STATUS "MTI Perfetto Plugin will be built as: ${CMAKE_BINARY_DIR}/lib/libperfetto_trace.so")
message(STATUS "Using ARM Fast Models from: ${FM_INSTALL_DIR}")

# Unit test for core components (no MTI dependencies)
add_executable(mti_plugin_core_test
    test_mti_plugin_core.cpp
)

target_link_libraries(mti_plugin_core_test
    mti_perfetto_core
    pthread
)

# Enable testing
enable_testing()
add_test(
    NAME MTIPluginCoreTest
    COMMAND mti_plugin_core_test
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

# Installation targets
install(TARGETS mti_perfetto_core DESTINATION lib)
install(TARGETS MTIPerfettoPlugin DESTINATION lib)
install(FILES TraceSourceConfig.h MTIPerfettoPlugin.h MTIPerfettoTrackManager.h
              TimebaseConfig.h TraceEventCallback.h PerfettoCategories.h
        DESTINATION include)
install(FILES trace_sources_config.json DESTINATION etc/mti-perfetto)
