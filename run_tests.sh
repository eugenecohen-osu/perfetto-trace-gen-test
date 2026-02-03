#!/bin/bash
#
# Run compiled test scenarios
# 
# Usage:
#   ./run_tests.sh              # Run all test scenarios
#   ./run_tests.sh verbose      # Run with verbose output
#   ./run_tests.sh help         # Show this message
#

set -e

# Get script directory
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Source common functions
source "${SCRIPT_DIR}/scripts/common.sh"

# Parse arguments
COMMAND="${1:-run}"

# Verify build exists
verify_build() {
    print_header "Verifying Build"
    
    if [ ! -d "${BUILD_DIR}" ]; then
        print_error "Build directory not found at ${BUILD_DIR}"
        print_info "Run './build_tests.sh' first to build the test harness"
        exit 1
    fi
    
    # Check if any test scenarios exist
    if ! ls "${BUILD_DIR}"/test_scenario_* &> /dev/null; then
        print_error "No test scenarios found in ${BUILD_DIR}"
        print_info "Run './build_tests.sh' to compile the test scenarios"
        exit 1
    fi
    
    print_success "Build verified"
}

# Run all test scenarios
run_all_tests() {
    print_header "Running Test Scenarios"
    
    cd "${BUILD_DIR}"
    
    # Find all test scenario executables
    local test_count=0
    local pass_count=0
    local fail_count=0
    
    for scenario in test_scenario_*; do
        if [ -x "${scenario}" ]; then
            test_count=$((test_count + 1))
            print_info "Running ${scenario}..."
            
            if ./${scenario} > /tmp/${scenario}.log 2>&1; then
                print_success "${scenario} passed"
                pass_count=$((pass_count + 1))
            else
                print_error "${scenario} failed"
                fail_count=$((fail_count + 1))
                if [ "$VERBOSE" = "true" ]; then
                    cat /tmp/${scenario}.log
                fi
            fi
        fi
    done
    
    cd "${SCRIPT_DIR}"
    
    # Summary
    echo ""
    print_header "Test Summary"
    echo "Total:  ${test_count}"
    echo "Passed: ${pass_count}"
    echo "Failed: ${fail_count}"
    
    if [ ${fail_count} -eq 0 ]; then
        print_success "All tests passed!"
        return 0
    else
        print_error "${fail_count} test(s) failed"
        return 1
    fi
}

# Run a specific test
run_specific_test() {
    local test_name=$1
    
    if [ -z "${test_name}" ]; then
        print_error "Test name required"
        exit 1
    fi
    
    local test_path="${BUILD_DIR}/test_scenario_${test_name}"
    
    if [ ! -x "${test_path}" ]; then
        print_error "Test not found: ${test_path}"
        exit 1
    fi
    
    print_header "Running Test: test_scenario_${test_name}"
    
    cd "${BUILD_DIR}"
    ./${test_path}
    print_success "Test completed"
    cd "${SCRIPT_DIR}"
}

# Show available tests
list_tests() {
    print_header "Available Test Scenarios"
    
    if [ ! -d "${BUILD_DIR}" ]; then
        print_error "Build directory not found"
        print_info "Run './build_tests.sh' first"
        exit 1
    fi
    
    echo "Test executables in ${BUILD_DIR}:"
    echo ""
    ls -1 "${BUILD_DIR}"/test_scenario_* 2>/dev/null | while read test; do
        echo "  - $(basename ${test})"
    done
    
    echo ""
    echo "Run a specific test:"
    echo "  ./run_tests.sh test simple_instruction"
    echo ""
    echo "Or run all tests:"
    echo "  ./run_tests.sh"
}

# Main execution
main() {
    print_header "Fast Models + Perfetto Test Harness - Run Tests"
    
    case "${COMMAND}" in
        run|'')
            verify_build
            run_all_tests
            ;;
        verbose)
            VERBOSE="true"
            verify_build
            run_all_tests
            ;;
        test)
            verify_build
            if [ -n "$2" ]; then
                run_specific_test "$2"
            else
                print_error "Test name required"
                print_info "Usage: ./run_tests.sh test <test_name>"
                echo ""
                list_tests
                exit 1
            fi
            ;;
        list)
            list_tests
            ;;
        help)
            echo "Usage: $0 [command]"
            echo ""
            echo "Commands:"
            echo "  (default)  - Run all test scenarios"
            echo "  verbose    - Run all tests with verbose output"
            echo "  test NAME  - Run a specific test (e.g., test simple_instruction)"
            echo "  list       - List all available test scenarios"
            echo "  help       - Show this help message"
            echo ""
            echo "Examples:"
            echo "  ./run_tests.sh"
            echo "  ./run_tests.sh verbose"
            echo "  ./run_tests.sh test instruction_heavy"
            echo "  ./run_tests.sh list"
            ;;
        *)
            print_error "Unknown command: ${COMMAND}"
            echo "Run '$0 help' for usage information"
            exit 1
            ;;
    esac
}

# Run main function
main "$@"
