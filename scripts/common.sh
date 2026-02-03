#!/bin/bash
#
# Common functions and variables for build/test/trace scripts
# Source this file in other scripts: source "${SCRIPT_DIR}/scripts/common.sh"
#

# Color codes for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Helper functions
print_header() {
    echo -e "${BLUE}========================================${NC}"
    echo -e "${BLUE}$1${NC}"
    echo -e "${BLUE}========================================${NC}"
}

print_success() {
    echo -e "${GREEN}✓ $1${NC}"
}

print_error() {
    echo -e "${RED}✗ $1${NC}"
}

print_info() {
    echo -e "${YELLOW}→ $1${NC}"
}

# Set up common paths if not already set
if [ -z "${SCRIPT_DIR}" ]; then
    SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
fi

TESTS_DIR="${TESTS_DIR:-${SCRIPT_DIR}/tests}"
BUILD_DIR="${BUILD_DIR:-${TESTS_DIR}/build}"
PERFETTO_DIR="${PERFETTO_DIR:-${SCRIPT_DIR}/perfetto}"
SDK_DIR="${SDK_DIR:-${SCRIPT_DIR}/sdk}"

# Export for use by sourcing scripts
export SCRIPT_DIR TESTS_DIR BUILD_DIR PERFETTO_DIR SDK_DIR
export RED GREEN YELLOW BLUE NC
export -f print_header print_success print_error print_info
