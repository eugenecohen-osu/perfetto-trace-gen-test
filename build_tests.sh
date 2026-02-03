#!/bin/bash
#
# Build script for Fast Models + Perfetto test harness
# This script builds the test infrastructure for validating trace generation
#
# Usage:
#   ./build_tests.sh                    # Build in Release mode
#   ./build_tests.sh debug              # Build in Debug mode
#   ./build_tests.sh clean              # Clean build
#   ./build_tests.sh run                # Build and run all tests
#   ./build_tests.sh trace              # Build and generate trace files
#

set -e  # Exit on error

# Color codes for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Configuration
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TESTS_DIR="${SCRIPT_DIR}/tests"
BUILD_DIR="${TESTS_DIR}/build"
PERFETTO_DIR="${SCRIPT_DIR}/perfetto"
SDK_DIR="${SCRIPT_DIR}/sdk"

# Default build type
BUILD_TYPE="Release"

# Parse arguments
COMMAND="${1:-build}"
# Source common functions
source "${SCRIPT_DIR}/scripts/common.sh"

# Verify prerequisites
verify_prerequisites() {
    print_header "Verifying Prerequisites"
    
    # Check for cmake
    if ! command -v cmake &> /dev/null; then
        print_error "cmake not found. Please install cmake 3.13 or later."
        exit 1
    fi
    print_success "cmake found: $(cmake --version | head -1)"
    
    # Check for make/ninja
    if ! command -v make &> /dev/null && ! command -v ninja &> /dev/null; then
        print_error "Neither make nor ninja found. Please install one of them."
        exit 1
    fi
    
    if command -v ninja &> /dev/null; then
        print_success "ninja found: $(ninja --version)"
        BUILD_SYSTEM="ninja"
    else
        print_success "make found"
        BUILD_SYSTEM="make"
    fi
    
    # Check for C++ compiler
    if ! command -v g++ &> /dev/null && ! command -v clang++ &> /dev/null; then
        print_error "No C++ compiler found. Please install g++ or clang++."
        exit 1
    fi
    
    if command -v clang++ &> /dev/null; then
        print_success "clang++ found: $(clang++ --version | head -1)"
        CXX_COMPILER="clang++"
    else
        print_success "g++ found: $(g++ --version | head -1)"
        CXX_COMPILER="g++"
    fi
    
    # Check for Perfetto SDK
    if [ ! -f "${SDK_DIR}/perfetto.h" ] && [ ! -f "${PERFETTO_DIR}/sdk/perfetto.h" ]; then
        print_error "Perfetto SDK not found at ${SDK_DIR}/perfetto.h or ${PERFETTO_DIR}/sdk/perfetto.h"
        print_info "Please ensure Perfetto has been built or SDK is in place"
        exit 1
    fi
    print_success "Perfetto SDK found"
    
    # Check for test directory
    if [ ! -d "${TESTS_DIR}" ]; then
        print_error "Tests directory not found at ${TESTS_DIR}"
        exit 1
    fi
    print_success "Tests directory found"
    
    # Check for CMakeLists.txt
    if [ ! -f "${TESTS_DIR}/CMakeLists.txt" ]; then
        print_error "CMakeLists.txt not found in ${TESTS_DIR}"
        exit 1
    fi
    print_success "CMakeLists.txt found"
}

# Clean build directory
clean_build() {
    print_header "Cleaning Build Directory"
    
    if [ -d "${BUILD_DIR}" ]; then
        print_info "Removing ${BUILD_DIR}"
        rm -rf "${BUILD_DIR}"
        print_success "Build directory cleaned"
    else
        print_info "Build directory does not exist, skipping"
    fi
}

# Configure CMake
configure_cmake() {
    print_header "Configuring CMake"
    
    # Create build directory
    mkdir -p "${BUILD_DIR}"
    
    # Run cmake
    print_info "Build type: ${BUILD_TYPE}"
    print_info "Build system: ${BUILD_SYSTEM}"
    
    cd "${BUILD_DIR}"
    
    if [ "${BUILD_SYSTEM}" = "ninja" ]; then
        cmake .. \
            -GNinja \
            -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" \
            -DCMAKE_CXX_COMPILER="${CXX_COMPILER}" \
            -DPERFETTO_DIR="${PERFETTO_DIR}" \
            -DSDK_DIR="${SDK_DIR}"
    else
        cmake .. \
            -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" \
            -DCMAKE_CXX_COMPILER="${CXX_COMPILER}" \
            -DPERFETTO_DIR="${PERFETTO_DIR}" \
            -DSDK_DIR="${SDK_DIR}"
    fi
    
    print_success "CMake configuration complete"
    cd "${SCRIPT_DIR}"
}

# Build targets
build_targets() {
    print_header "Building Test Harness"
    
    cd "${BUILD_DIR}"
    
    if [ "${BUILD_SYSTEM}" = "ninja" ]; then
        print_info "Building with Ninja..."
        ninja
    else
        print_info "Building with Make..."
        make -j$(nproc)
    fi
    
    print_success "Build complete"
    cd "${SCRIPT_DIR}"
}

# Run all tests
run_tests() {
    print_header "Running Tests"
    
    cd "${BUILD_DIR}"
    
    # List available test targets
    if [ "${BUILD_SYSTEM}" = "ninja" ]; then
        TARGETS=$(ninja -t targets 2>/dev/null | grep -oP 'test_scenario_\K\w+' | sort -u)
    else
        # For make, we need to check what executables exist
        TARGETS=$(ls test_scenario_* 2>/dev/null | sed 's/test_scenario_//' | sed 's/:.*//' || true)
    fi
    
    if [ -z "${TARGETS}" ]; then
        print_info "No test targets found, using ctest"
        ctest --output-on-failure || true
    else
        print_info "Found test scenarios: ${TARGETS}"
        for target in ${TARGETS}; do
            print_info "Running test_scenario_${target}..."
            ./test_scenario_${target} && print_success "test_scenario_${target} passed" || print_error "test_scenario_${target} failed"
        done
    fi
    
    cd "${SCRIPT_DIR}"
}

# Generate trace files
generate_traces() {
    print_header "Generating Trace Files"
    
    cd "${BUILD_DIR}"
    
    if [ "${BUILD_SYSTEM}" = "ninja" ]; then
        ninja generate_test_traces || true
    else
        make generate_test_traces || true
    fi
    
    # If targets aren't configured, run scenarios manually
    if [ ! -f "${BUILD_DIR}/simple_instruction_trace.pftrace" ]; then
        print_info "Running trace generation manually..."
        
        for scenario in test_scenario_*; do
            if [ -x "${scenario}" ]; then
                print_info "Generating traces from ${scenario}..."
                ./${scenario} && print_success "Traces generated from ${scenario}" || print_error "Failed to generate traces from ${scenario}"
            fi
        done
    fi
    
    # List generated traces
    print_info "Generated trace files:"
    ls -lh *.pftrace 2>/dev/null || print_error "No trace files generated"
    
    cd "${SCRIPT_DIR}"
}

# Display build summary
show_summary() {
    print_header "Build Complete"
    
    echo "Build Directory:   ${BUILD_DIR}"
    echo "Build Type:        ${BUILD_TYPE}"
    echo "Build System:      ${BUILD_SYSTEM}"
    echo "C++ Compiler:      ${CXX_COMPILER}"
    echo "Perfetto SDK:      ${SDK_DIR}/perfetto.h"
    echo ""
    echo "Compiled test executables:"
    if [ -d "${BUILD_DIR}" ]; then
        ls -1 "${BUILD_DIR}"/test_scenario_* 2>/dev/null | xargs -I {} basename {} || echo "  (none yet)"
    fi
    
    echo ""
    echo "Next steps:"
    echo "  1. Run tests:  ./run_tests.sh"
    echo "  2. Generate traces: ./generate_traces.sh"
    echo "  3. Do both: ./scripts/all.sh"
}

# Main execution
main() {
    print_header "Fast Models + Perfetto Test Harness - Build"
    print_info "Build only (use ./run_tests.sh or ./generate_traces.sh for other operations)"
    echo ""
    
    case "${COMMAND}" in
        build)
            verify_prerequisites
            configure_cmake
            build_targets
            echo ""
            show_summary
            ;;
        debug)
            BUILD_TYPE="Debug"
            verify_prerequisites
            configure_cmake
            build_targets
            echo ""
            show_summary
            ;;
        clean)
            clean_build
            ;;
        cleanall)
            clean_build
            print_success "All build artifacts removed"
            ;;
        help)
            echo "Usage: $0 [command]"
            echo ""
            echo "Commands:"
            echo "  build       - Build in Release mode (default)"
            echo "  debug       - Build in Debug mode with debug symbols"
            echo "  clean       - Remove build directory"
            echo "  cleanall    - Remove all build artifacts"
            echo "  run         - Build and run all tests"
            echo "  trace       - Build and generate trace files"
            echo "  reconfigure - Clean and reconfigure cmake"
            echo "  help        - Show this help message"
             echo ""
            echo "Examples:"
            echo "  $0              # Build in Release mode"
            echo "  $0 debug        # Build in Debug mode"
            echo "  $0 clean        # Clean build directory"
            echo ""
            echo "Separate scripts:"
            echo "  ./run_tests.sh       # Run compiled test scenarios"
            echo "  ./generate_traces.sh # Generate .pftrace files"
            echo "  ./scripts/all.sh     # Build, test, and generate traces"
            ;;
        *)
            print_error "Unknown command: ${COMMAND}"
            echo "Run '$0 help' for usage information"
            exit 1
            ;;
    esac
}

# Run main function
main

print_success "Done!"
print_info "Next steps:"
print_info "  Run tests: ./run_tests.sh"
print_info "  Generate traces: ./generate_traces.sh"
print_info "  Or all together: ./scripts/all.sh"

