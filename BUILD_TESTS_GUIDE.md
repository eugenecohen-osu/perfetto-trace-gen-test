# Test Harness Build Script - Quick Reference

## Overview

The `build_tests.sh` script automates the building and testing of the Fast Models + Perfetto test harness. It handles:
- Prerequisite verification (cmake, compilers, Perfetto SDK)
- CMake configuration
- Build system selection (Ninja or Make)
- Trace file generation
- Test execution

## Quick Start

```bash
# Build test harness
./build_tests.sh

# Build and generate all trace files
./build_tests.sh trace

# Build everything and run tests
./build_tests.sh run

# Clean previous build
./build_tests.sh clean
```
## Test Harness Scripts - Quick Reference

The test harness uses **modular scripts** for different operations:

| Script | Purpose | When to Use |
|--------|---------|-------------|
| `build_tests.sh` | Build only | Iterative development, code changes |
| `run_tests.sh` | Test only | After build, verify functionality |
| `generate_traces.sh` | Generate traces only | After build, create .pftrace files |
| `scripts/all.sh` | Build + Test + Trace | Complete workflow, CI/CD |

## Quick Start

### Option 1: Everything at Once (Recommended for first run)
```bash
./scripts/all.sh
```
This will:
1. Verify prerequisites
2. Build test harness
3. Run all tests
4. Generate all trace files
5. Show summary

### Option 2: Step by Step (Recommended for development)
```bash
# Build once
./build_tests.sh

# Run tests repeatedly while developing
./run_tests.sh

# When ready, generate traces
./generate_traces.sh
```

### Option 3: Specific Tasks
```bash
./build_tests.sh debug        # Debug build
./run_tests.sh verbose        # Tests with output
./generate_traces.sh list     # List available scenarios
```
## Command Reference

| Command | Purpose | Output |
|---------|---------|--------|
| `./build_tests.sh` | Build in Release mode (default) | `tests/build/` with compiled test executables |
| `./build_tests.sh debug` | Build in Debug mode | `tests/build/` with debug symbols |
| `./build_tests.sh trace` | Build and generate all trace files | `*.pftrace` files in `tests/build/` |
| `./build_tests.sh run` | Build, run tests, generate traces | Combined output |
| `./build_tests.sh clean` | Remove build directory | Cleanup only |
| `./build_tests.sh cleanall` | Remove all artifacts | Full cleanup |
| `./build_tests.sh reconfigure` | Clean and reconfigure cmake | Fresh build setup |
| `./build_tests.sh help` | Show help message | Usage information |
## Script Commands

### build_tests.sh - Build Test Harness
```bash
./build_tests.sh              # Release build (default)
./build_tests.sh debug        # Debug build with symbols
./build_tests.sh clean        # Remove build artifacts
./build_tests.sh cleanall     # Complete cleanup
./build_tests.sh help         # Show help
```

### run_tests.sh - Execute Tests
```bash
./run_tests.sh                # Run all tests
./run_tests.sh verbose        # Run with detailed output
./run_tests.sh test simple_instruction    # Run specific test
./run_tests.sh list           # List available tests
./run_tests.sh help           # Show help
```

### generate_traces.sh - Create Trace Files
```bash
./generate_traces.sh          # Generate all traces
./generate_traces.sh simple_instruction   # Specific scenario
./generate_traces.sh list     # List scenarios
./generate_traces.sh stats    # Show trace file sizes
./generate_traces.sh help     # Show help
```

### scripts/all.sh - Complete Workflow
```bash
./scripts/all.sh              # Build → Test → Trace
./scripts/all.sh debug        # Debug build variant
```

## Generated Files

### Trace Files (`.pftrace`)
After running `./build_tests.sh trace`, you'll find in `tests/build/`:
After running `./generate_traces.sh`, you'll find in `tests/build/`:

| File | Size | Events | Cores | Purpose |
|------|------|--------|-------|---------|
| `simple_instruction_trace.pftrace` | ~300 KB | 10k | 1 | Baseline functionality |
| `instruction_heavy_trace.pftrace` | ~8 MB | 410k | 4 | Multi-core load |
| `interrupt_handling_trace.pftrace` | ~100 KB | 2.2k | 1 | Handler slices |
| `multi_core_trace.pftrace` | ~4 MB | 207k | 4 | Per-core validation |
| `interleaved_sources_trace.pftrace` | ~500 KB | 12.2k | 1 | Mixed event types |

### Executables
Compiled test scenario executables:
- `test_scenario_simple_instruction`
- `test_scenario_instruction_heavy`
- `test_scenario_interrupt_handling`
- `test_scenario_multi_core`
- `test_scenario_interleaved_sources`

## Workflow Examples

### 1. First Build (with verification)
```bash
./build_tests.sh run
```
This will:
1. Verify cmake, compilers, Perfetto SDK
2. Configure CMake
3. Compile all test scenarios
4. Run tests
5. Generate all trace files
6. Show summary with file locations

### 2. Iterate on Code Changes
```bash
./build_tests.sh
```
Rebuilds incrementally. CMake will only recompile changed files.

### 3. Clean Rebuild After Large Changes
```bash
./build_tests.sh reconfigure
```
Removes old build and starts fresh.

### 4. Generate Traces Only (fast)
```bash
./build_tests.sh trace
```
Assumes already built. If not found, rebuilds.

### 5. Debug a Test
```bash
./build_tests.sh debug
./build_tests.sh trace
gdb tests/build/test_scenario_simple_instruction
## Workflow Examples

### 1. First Time: Complete Setup
```bash
./scripts/all.sh
```

### 2. Iterative Development: Build → Test → Trace
```bash
# Edit code
vim tests/scenarios/test_scenario_simple_instruction.cc

# Rebuild (fast, incremental)
./build_tests.sh

# Test immediately
./run_tests.sh test simple_instruction

# If good, generate trace
./generate_traces.sh simple_instruction
```

### 3. Debug a Specific Scenario
```bash
./build_tests.sh debug
gdb ./tests/build/test_scenario_simple_instruction
```

### 4. Run All Tests with Verbose Output
```bash
./run_tests.sh verbose
```

### 5. Generate Traces Only (Already Built)
```bash
./generate_traces.sh
```

### 6. Check Generated Trace Sizes
```bash
./generate_traces.sh stats
```

### 7. Clean Rebuild
```bash
./build_tests.sh clean
./scripts/all.sh
```
```

## Features

### Automatic Detection
- **Build System**: Prefers Ninja if available, falls back to Make
- **Compiler**: Uses Clang if available, falls back to GCC
- **Parallelization**: Uses `make -j$(nproc)` for automatic parallel builds

### Prerequisites Verification
The script checks for:
- ✓ cmake (3.13+)
- ✓ Build system (ninja or make)
- ✓ C++ compiler (clang++ or g++)
- ✓ Perfetto SDK (at `sdk/perfetto.h` or `perfetto/sdk/perfetto.h`)
- ✓ Tests directory structure

### Error Handling
- Exits on first error (set -e)
- Colored output for visibility
- Detailed error messages
- Prerequisites verification before building

### Build Configuration
CMake receives:
- `CMAKE_BUILD_TYPE`: Release or Debug
- `CMAKE_CXX_COMPILER`: Auto-detected compiler
- `PERFETTO_DIR`: Path to Perfetto source
- `SDK_DIR`: Path to SDK headers
## Script Architecture

### Shared Components (`scripts/common.sh`)
- Color output functions (`print_header`, `print_success`, `print_error`, `print_info`)
- Common path variables (`SCRIPT_DIR`, `BUILD_DIR`, `SDK_DIR`)
- Exported for use by all scripts

### Build Script (`build_tests.sh`)
- Prerequisite verification
- CMake configuration
- Compilation
- ~150 lines, focused on building

### Test Script (`run_tests.sh`)
- Verifies build exists
- Lists available tests
- Runs individual or all tests
- Reports pass/fail
- ~180 lines, focused on testing

### Trace Script (`generate_traces.sh`)
- Verifies build exists
- Lists available scenarios
- Runs trace generation
- Shows statistics
- ~200 lines, focused on trace generation

### Orchestration Script (`scripts/all.sh`)
- Calls all three scripts in sequence
- Handles build mode selection
- Shows comprehensive summary
- ~100 lines, focused on workflow

## Troubleshooting

### "cmake not found"
```bash
# Ubuntu/Debian
sudo apt-get install cmake

# macOS
brew install cmake

# or download from https://cmake.org/download/
```

### "Perfetto SDK not found"
The script looks for `perfetto.h` at:
1. `sdk/perfetto.h` (from `sdk/` directory)
2. `perfetto/sdk/perfetto.h` (from Perfetto build)

If Perfetto isn't built:
```bash
# Either copy sdk/perfetto.h to your workspace
# Or build perfetto (see DEVELOPMENT_ROADMAP.md)
```

### Build Fails with Compiler Error
Verify C++ standard support:
```bash
g++ -std=c++17 -v

# Or try with clang
clang++ -std=c++17 -v
```

### Ninja/Make not found
Install build system:
```bash
# Ubuntu/Debian
sudo apt-get install ninja-build    # or make

# macOS  
brew install ninja                  # or use system make
```

### CMake Configuration Issues
Clean and reconfigure:
```bash
./build_tests.sh cleanall
### Test Execution Failures

**Problem**: Tests fail after build
```bash
./run_tests.sh verbose    # See detailed output
```

**Problem**: Build directory not found
```bash
./build_tests.sh           # Rebuild first
./run_tests.sh
```

**Problem**: No trace files generated
```bash
./run_tests.sh             # Verify tests pass first
./generate_traces.sh       # Then generate traces
```

### Missing Dependencies

| Tool | Ubuntu/Debian | macOS |
|------|---|---|
| cmake | `apt-get install cmake` | `brew install cmake` |
| make | `apt-get install build-essential` | Xcode CLT |
| ninja | `apt-get install ninja-build` | `brew install ninja` |
| clang | `apt-get install clang` | Xcode CLT |
| g++ | `apt-get install g++` | Xcode CLT |
./build_tests.sh reconfigure
```

## File Locations

```
/home/eugene/git/gtp2/
├── build_tests.sh              ← You are here
├── tests/
│   ├── CMakeLists.txt
│   ├── README.md
│   ├── build/                  ← Output directory
│   │   ├── *.pftrace           ← Generated traces
│   │   └── test_scenario_*     ← Compiled executables
│   ├── common/
│   │   ├── timebase_config.h
│   │   ├── trace_generator.h/cc
│   │   └── trace_validator.h/cc
│   └── scenarios/
│       └── test_scenario_*.cc
├── perfetto/                   ← Perfetto source
├── sdk/
│   └── perfetto.h              ← SDK header (or from perfetto/sdk/)
└── ARM/
    └── FastModelsPortfolio_11.30/
```
/home/eugene/git/gtp2/
├── build_tests.sh           ← Build compilation
├── run_tests.sh             ← Run tests
├── generate_traces.sh       ← Generate traces
├── scripts/
│   ├── common.sh            ← Shared functions
│   └── all.sh               ← Complete workflow
├── tests/
│   ├── CMakeLists.txt
│   ├── README.md
│   ├── build/               ← Build output directory
│   │   ├── *.pftrace        ← Generated trace files
│   │   └── test_scenario_*  ← Compiled executables
│   ├── common/
│   │   ├── timebase_config.h
│   │   ├── trace_generator.h/cc
│   │   └── trace_validator.h/cc
│   └── scenarios/
│       └── test_scenario_*.cc
├── perfetto/                ← Perfetto source
├── sdk/
│   └── perfetto.h           ← SDK header
└── ARM/
    └── FastModelsPortfolio_11.30/
```
```

## Environment Variables (Optional)

You can override defaults by exporting before running:

```bash
# Use specific compiler
export CXX=clang++
./build_tests.sh

# Use custom build directory
# (Not directly supported, edit script if needed)
```

## Performance Optimization

### Parallel Builds
Already uses all CPU cores automatically via `make -j$(nproc)` or Ninja.

### Incremental Builds
Only rebuilds changed files:
```bash
# First build: slow
./build_tests.sh

# Subsequent builds: fast (if no changes)
./build_tests.sh
```

### Release vs Debug
Release builds are faster to run but slower to compile:
```bash
./build_tests.sh          # Release (fast execution, slower build)
./build_tests.sh debug    # Debug (slow execution, faster build)
```

## Integration with Development Workflow

### For Development Loop
```bash
# 1. Edit test scenario file
# vim tests/scenarios/test_scenario_simple_instruction.cc

# 2. Quick rebuild
./build_tests.sh

# 3. Run specific test
./tests/build/test_scenario_simple_instruction

# 4. View trace
# Upload tests/build/simple_instruction_trace.pftrace to https://ui.perfetto.dev
```

### For CI/CD
```bash
# In CI script:
./build_tests.sh run > /tmp/build.log 2>&1
if [ $? -eq 0 ]; then
    echo "All tests passed"
    # Upload traces for analysis
else
    echo "Tests failed"
    cat /tmp/build.log
    exit 1
fi
```

### For Batch Processing
```bash
#!/bin/bash
# Generate all traces for batch processing
./build_tests.sh trace

# Process all generated .pftrace files
for trace in tests/build/*.pftrace; do
    echo "Processing $trace"
    perfetto/tools/traceconv text "$trace" > "${trace%.pftrace}.txt"
done
## Development Workflow Examples

### Quick Iteration Loop
```bash
# Initial setup
./scripts/all.sh

# During development: edit → build → test
while true; do
    vim tests/scenarios/test_scenario_simple_instruction.cc  # Edit
    ./build_tests.sh                                          # Build
    ./run_tests.sh test simple_instruction                    # Test
    # Check output
done
```

### Generate Traces for Analysis
```bash
# Build once
./build_tests.sh

# Generate individual traces as needed
./generate_traces.sh simple_instruction
./generate_traces.sh instruction_heavy

# Check sizes
./generate_traces.sh stats
```

### CI/CD Pipeline
```bash
#!/bin/bash
set -e
./scripts/all.sh > /tmp/build.log 2>&1

# Upload traces to S3 for review
aws s3 cp tests/build/*.pftrace s3://traces/

# Notify team
echo "Build passed. Traces uploaded."
```

### Cleanup
```bash
# Remove build directory
./build_tests.sh clean

# Complete cleanup
./build_tests.sh cleanall
```
```

## Next Steps

1. **Run first build**: `./build_tests.sh`
2. **Generate traces**: `./build_tests.sh trace`
3. **View in Perfetto UI**: Upload `tests/build/*.pftrace` to https://ui.perfetto.dev
4. **Analyze traces**: Use SQL queries in Perfetto or tools like `traceconv`
5. **Iterate**: Modify test scenarios in `tests/scenarios/` and rebuild
## Next Steps

1. **First time**: `./scripts/all.sh` (builds, tests, generates traces)
2. **Development**: `./build_tests.sh` → `./run_tests.sh` → `./generate_traces.sh`
3. **View traces**: Upload `tests/build/*.pftrace` to https://ui.perfetto.dev
4. **Analyze**: Use SQL or text conversion: `perfetto/tools/traceconv text trace.pftrace`
5. **Iterate**: Edit code → rebuild → test → trace

## See Also

- [tests/README.md](tests/README.md) - Test harness documentation
- [PERFETTO_TRACE_GENERATOR_TEST_PLAN.md](PERFETTO_TRACE_GENERATOR_TEST_PLAN.md) - Test specification
- [DEVELOPMENT_ROADMAP.md](DEVELOPMENT_ROADMAP.md) - Overall development plan
## See Also

- [tests/README.md](tests/README.md) - Test harness documentation
- [PERFETTO_TRACE_GENERATOR_TEST_PLAN.md](PERFETTO_TRACE_GENERATOR_TEST_PLAN.md) - Test specification
- [DEVELOPMENT_ROADMAP.md](DEVELOPMENT_ROADMAP.md) - Overall development plan
- [INDEX.md](INDEX.md) - Complete project index
