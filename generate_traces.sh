#!/bin/bash
#
# Generate .pftrace files from test scenarios
#
# Usage:
#   ./generate_traces.sh              # Generate all trace files
#   ./generate_traces.sh <scenario>   # Generate trace from specific scenario
#   ./generate_traces.sh list         # List all scenarios
#   ./generate_traces.sh help         # Show this message
#

set -e

# Get script directory
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Source common functions
source "${SCRIPT_DIR}/scripts/common.sh"

# Parse arguments
COMMAND="${1:-all}"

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

# Generate traces from all scenarios
generate_all_traces() {
    print_header "Generating All Trace Files"
    
    cd "${BUILD_DIR}"
    
    local total_size=0
    local file_count=0
    
    for scenario in test_scenario_*; do
        if [ -x "${scenario}" ]; then
            print_info "Running ${scenario}..."
            
            if ./${scenario}; then
                print_success "${scenario} completed"
            else
                print_error "${scenario} failed"
            fi
        fi
    done
    
    # List generated traces
    echo ""
    print_header "Generated Trace Files"
    
    if ls *.pftrace &> /dev/null; then
        ls -lh *.pftrace | while read line; do
            echo "  $line"
        done
        
        # Calculate total size
        total_size=$(du -sh . | cut -f1)
        echo ""
        print_success "Total trace data: ${total_size}"
    else
        print_error "No trace files generated"
        cd "${SCRIPT_DIR}"
        exit 1
    fi
    
    cd "${SCRIPT_DIR}"
}

# Generate trace from specific scenario
generate_specific_trace() {
    local scenario_name=$1
    
    if [ -z "${scenario_name}" ]; then
        print_error "Scenario name required"
        exit 1
    fi
    
    local scenario_path="${BUILD_DIR}/test_scenario_${scenario_name}"
    
    if [ ! -x "${scenario_path}" ]; then
        print_error "Scenario not found: ${scenario_path}"
        print_info "Available scenarios:"
        list_scenarios
        exit 1
    fi
    
    print_header "Generating Trace: ${scenario_name}"
    
    cd "${BUILD_DIR}"
    
    if ./${scenario_path}; then
        print_success "Trace generation completed"
        
        # Show resulting trace file
        print_info "Generated trace file(s):"
        ls -lh *${scenario_name}* 2>/dev/null || echo "  (trace file path may differ)"
    else
        print_error "Trace generation failed"
        cd "${SCRIPT_DIR}"
        exit 1
    fi
    
    cd "${SCRIPT_DIR}"
}

# List all available scenarios
list_scenarios() {
    print_header "Available Test Scenarios"
    
    if [ ! -d "${BUILD_DIR}" ]; then
        print_error "Build directory not found"
        print_info "Run './build_tests.sh' first"
        exit 1
    fi
    
    echo "Scenarios available for trace generation:"
    echo ""
    ls -1 "${BUILD_DIR}"/test_scenario_* 2>/dev/null | while read scenario; do
        scenario_name=$(basename "${scenario}" | sed 's/test_scenario_//')
        echo "  - ${scenario_name}"
    done
    
    echo ""
    echo "Generate traces:"
    echo "  ./generate_traces.sh            # All scenarios"
    echo "  ./generate_traces.sh <scenario> # Specific scenario"
}

# Show trace file statistics
show_trace_stats() {
    print_header "Trace File Statistics"
    
    if [ ! -d "${BUILD_DIR}" ]; then
        print_error "Build directory not found"
        exit 1
    fi
    
    cd "${BUILD_DIR}"
    
    if ! ls *.pftrace &> /dev/null; then
        print_error "No trace files found"
        print_info "Run './generate_traces.sh' to generate traces"
        cd "${SCRIPT_DIR}"
        exit 1
    fi
    
    echo "Trace Files in ${BUILD_DIR}:"
    echo ""
    printf "%-40s %10s\n" "File" "Size"
    printf "%-40s %10s\n" "----" "----"
    
    local total_size=0
    ls -lh *.pftrace 2>/dev/null | while read -r line; do
        size=$(echo "$line" | awk '{print $5}')
        file=$(echo "$line" | awk '{print $9}')
        printf "%-40s %10s\n" "$file" "$size"
    done
    
    echo ""
    total=$(du -sh . | cut -f1)
    echo "Total: ${total}"
    
    cd "${SCRIPT_DIR}"
}

# Main execution
main() {
    print_header "Fast Models + Perfetto Test Harness - Generate Traces"
    
    case "${COMMAND}" in
        all|'')
            verify_build
            generate_all_traces
            ;;
        list)
            list_scenarios
            ;;
        stats)
            show_trace_stats
            ;;
        help)
            echo "Usage: $0 [command]"
            echo ""
            echo "Commands:"
            echo "  (default)  - Generate traces from all scenarios"
            echo "  <scenario> - Generate trace from specific scenario"
            echo "  list       - List available scenarios"
            echo "  stats      - Show trace file statistics"
            echo "  help       - Show this help message"
            echo ""
            echo "Examples:"
            echo "  ./generate_traces.sh"
            echo "  ./generate_traces.sh simple_instruction"
            echo "  ./generate_traces.sh instruction_heavy"
            echo "  ./generate_traces.sh list"
            echo "  ./generate_traces.sh stats"
            ;;
        *)
            # Treat as scenario name
            verify_build
            generate_specific_trace "${COMMAND}"
            ;;
    esac
}

# Run main function
main "$@"
