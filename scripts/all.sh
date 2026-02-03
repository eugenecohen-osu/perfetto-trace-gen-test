#!/bin/bash
#
# Complete workflow: build, run tests, and generate traces
#
# Usage:
#   ./scripts/all.sh       # Build, run tests, and generate traces
#   ./scripts/all.sh debug # Debug build, then test and generate
#

set -e

# Get script directory
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

# Source common functions
source "${SCRIPT_DIR}/scripts/common.sh"

# Parse arguments
BUILD_MODE="${1:-release}"

# Colors already defined in common.sh
main() {
    print_header "Fast Models + Perfetto - Complete Workflow"
    print_info "Build → Test → Generate Traces"
    echo ""
    
    # Step 1: Build
    print_header "Step 1: Building Test Harness"
    
    if [ "${BUILD_MODE}" = "debug" ]; then
        bash "${SCRIPT_DIR}/build_tests.sh" debug
    else
        bash "${SCRIPT_DIR}/build_tests.sh" build
    fi
    
    echo ""
    
    # Step 2: Run Tests
    print_header "Step 2: Running Tests"
    
    bash "${SCRIPT_DIR}/run_tests.sh" run
    
    echo ""
    
    # Step 3: Generate Traces
    print_header "Step 3: Generating Traces"
    
    bash "${SCRIPT_DIR}/generate_traces.sh" all
    
    echo ""
    
    # Final Summary
    print_header "Complete Workflow Summary"
    
    echo "✓ Build completed"
    echo "✓ Tests executed"
    echo "✓ Traces generated"
    echo ""
    echo "Trace files:"
    if [ -d "${BUILD_DIR}" ] && ls "${BUILD_DIR}"/*.pftrace &> /dev/null; then
        ls -lh "${BUILD_DIR}"/*.pftrace | awk '{print "  " $9 " (" $5 ")"}'
    else
        echo "  (none found)"
    fi
    
    echo ""
    echo "Next steps:"
    echo "  1. Upload .pftrace files to https://ui.perfetto.dev"
    echo "  2. Or convert to text: perfetto/tools/traceconv text <trace.pftrace>"
    echo "  3. Or query with SQL: perfetto/tools/trace_processor_shell <trace.pftrace>"
    
    print_success "All done!"
}

# Run main function
main "$@"
