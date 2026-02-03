# Test Harness Scripts - Architecture

## Script Organization

```
                     ┌─────────────────────┐
                     │   scripts/common.sh │
                     │  (shared functions) │
                     └──────────┬──────────┘
                                │
                    ┌───────────┼───────────┐
                    │           │           │
                    ▼           ▼           ▼
            ┌──────────────┐  ┌──────────────┐  ┌──────────────┐
            │build_tests.sh│  │run_tests.sh  │  │generate_traces│
            │ - verify     │  │ - run tests  │  │ - run         │
            │ - configure  │  │ - list tests │  │ - list        │
            │ - compile    │  │ - summary    │  │ - statistics  │
            └──────────────┘  └──────────────┘  └──────────────┘
                    │                │                │
                    └────────────────┼────────────────┘
                                     │
                              ┌──────▼──────┐
                              │scripts/all.sh│
                              │(orchestration)
                              └──────────────┘
```

## Execution Flow

### Option 1: Complete Workflow (Recommended for CI/CD)
```
./scripts/all.sh
    │
    ├─► ./build_tests.sh
    │   ├─ Verify prerequisites
    │   ├─ Configure CMake
    │   └─ Compile
    │
    ├─► ./run_tests.sh
    │   ├─ Run all test scenarios
    │   └─ Report results
    │
    └─► ./generate_traces.sh
        ├─ Run trace generation
        └─ Show statistics
```

### Option 2: Development Iteration
```
Edit code
    │
    ├─► ./build_tests.sh (incremental)
    │   └─ Compile only changed files
    │
    ├─► ./run_tests.sh (verify)
    │   └─ Run specific test
    │
    └─► ./generate_traces.sh (visualize)
        └─ Generate .pftrace file
```

## Script Dependencies

```
                          ┌────────────────┐
                          │tests/CMakeLists│
                          │ test scenarios │
                          └────────────────┘
                                 △
                                 │
                          ┌──────┴───────┐
                          │              │
                   ┌──────▼──────┐ ┌────▼──────────┐
                   │build_tests  │ │generates      │
                   │configures   │ │executables at:│
                   │& compiles   │ │tests/build/   │
                   └──────┬──────┘ └────▲──────────┘
                          │             │
                    ┌─────▼─────┐  ┌────┴──────┐
                    │           │  │           │
            ┌───────▼──────┐ ┌──▼──▼────┐ ┌──▼──────────┐
            │run_tests.sh  │ │generate  │ │ generates   │
            │executes      │ │_traces.sh│ │ .pftrace at:│
            │test binaries │ │executes  │ │ tests/build/│
            │             │ │binaries  │ │             │
            └──────────────┘ └──────────┘ └─────────────┘
```

## Data Flow

```
                    Source Code
                   (tests/scenarios/*.cc,
                    common/timebase_config.h,
                    trace_generator.h/cc)
                          │
                          ▼
        ┌──────────────────────────────────┐
        │        build_tests.sh            │
        │   CMake + Compiler               │
        └──────────────────────────────────┘
                          │
                          ▼
        ┌──────────────────────────────────┐
        │   tests/build/                   │
        │   - test_scenario_*              │
        │   (compiled executables)         │
        └──────────────────────────────────┘
                   │              │
      ┌────────────▼──┐   ┌───────▼────────────┐
      │                │   │                   │
      ▼                ▼   ▼                   │
  ┌─────────────┐ ┌──────────────┐           │
  │run_tests.sh │ │generate_     │           │
  │             │ │traces.sh     │           │
  │ Reports:   │ │              │           │
  │ - Pass/Fail │ │ Generates:  │           │
  │ - Counts   │ │ .pftrace    │           │
  └─────────────┘ │ files      │           │
                  └──────────────┘           │
                          │                 │
                          ▼                 │
              tests/build/*.pftrace  ◄──────┘
                (Trace files for visualization)
```

## File Organization

```
/home/eugene/git/gtp2/
│
├── build_tests.sh              ← Build only
├── run_tests.sh                ← Test only  
├── generate_traces.sh          ← Trace generation only
│
├── scripts/
│   ├── common.sh               ← Shared utilities
│   └── all.sh                  ← Full workflow
│
├── tests/
│   ├── CMakeLists.txt          ← Build config
│   ├── common/
│   │   ├── timebase_config.h/cc
│   │   ├── trace_generator.h/cc
│   │   └── trace_validator.h/cc
│   ├── scenarios/
│   │   ├── test_scenario_simple_instruction.cc
│   │   ├── test_scenario_instruction_heavy.cc
│   │   ├── test_scenario_interrupt_handling.cc
│   │   ├── test_scenario_multi_core.cc
│   │   └── test_scenario_interleaved_sources.cc
│   └── build/                  ← Output directory
│       ├── test_scenario_*     ← Compiled binaries
│       └── *.pftrace           ← Generated traces
│
├── perfetto/                   ← Perfetto source
├── sdk/
│   └── perfetto.h              ← SDK header
└── ARM/
    └── FastModelsPortfolio_11.30/
```

## Usage Patterns

### Single Command (All-in-One)
```bash
./scripts/all.sh
↓
Builds everything, runs tests, generates traces
↓
One command, complete result
```

### Multi-Step (Development)
```bash
Step 1: ./build_tests.sh
Step 2: ./run_tests.sh
Step 3: ./generate_traces.sh
↓
More control, can stop at any step
↓
Better for iterative development
```

### Selective (Specific Tasks)
```bash
./build_tests.sh debug           # Debug build
./run_tests.sh test <scenario>   # Single test
./generate_traces.sh <scenario>  # Single trace
↓
Fine-grained control
↓
Optimal for focused debugging
```

## Error Handling & Recovery

```
Error at Build Stage?
    ├─ ./build_tests.sh cleanall  (full cleanup)
    ├─ ./build_tests.sh           (rebuild)
    └─ ./run_tests.sh             (verify)

Error at Test Stage?
    ├─ ./run_tests.sh verbose     (see details)
    ├─ ./run_tests.sh test <name> (test individually)
    └─ gdb ./tests/build/<test>   (debug)

Error at Trace Stage?
    ├─ ./run_tests.sh             (verify tests pass)
    └─ ./generate_traces.sh       (retry)
```

## Performance Characteristics

```
build_tests.sh
├─ First run: ~30-60s (includes cmake config)
├─ Incremental: ~5-15s (only changed files)
└─ Dependencies: cmake, compiler, Perfetto SDK

run_tests.sh
├─ All tests: ~10-30s
├─ Single test: ~2-5s
└─ Dependencies: compiled binaries

generate_traces.sh
├─ All scenarios: ~15-45s
├─ Single scenario: ~2-10s
└─ Output: 12-15 MB total

scripts/all.sh (Complete)
├─ First run: ~60-120s
├─ Subsequent: ~30-60s
└─ Full CI/CD cycle
```

## Customization Points

```
scripts/common.sh
├─ Color scheme (RED, GREEN, YELLOW, BLUE)
├─ Output functions (print_header, print_success, etc.)
└─ Path defaults (SCRIPT_DIR, BUILD_DIR, etc.)

build_tests.sh
├─ CMAKE_BUILD_TYPE (Release/Debug)
├─ Build system (Ninja/Make auto-detect)
├─ Compiler (Clang/GCC auto-detect)
└─ Parallelization (make -j$(nproc))

run_tests.sh
├─ Test selection (all/specific/list)
├─ Verbosity (normal/verbose)
└─ Reporting (summary/detailed)

generate_traces.sh
├─ Scenario selection (all/specific/list)
├─ Output directory (tests/build/)
└─ Statistics reporting
```

## Integration with Other Tools

```
Scripts ──────────────────────────────────────────────────────────┐
    │                                                               │
    ├─► CMake                    (Build configuration)             │
    ├─► Make/Ninja              (Build system)                     │
    ├─► Clang/GCC               (C++ compiler)                     │
    ├─► Perfetto SDK            (Trace generation)                 │
    │                                                               │
    └─► Perfetto UI (ui.perfetto.dev)  ◄─── .pftrace files ──────┘
    └─► traceconv               (Text conversion)
    └─► trace_processor_shell   (SQL queries)
    └─► GDB                     (Debugging)
```

---

## Quick Reference Table

| Task | Command | Time | Output |
|------|---------|------|--------|
| Build only | `./build_tests.sh` | 5-60s | Binaries |
| Test only | `./run_tests.sh` | 10-30s | Reports |
| Trace only | `./generate_traces.sh` | 15-45s | .pftrace files |
| All | `./scripts/all.sh` | 30-120s | Everything |
| Debug build | `./build_tests.sh debug` | 10-60s | Symbols |
| Specific test | `./run_tests.sh test X` | 2-5s | Result |
| Specific trace | `./generate_traces.sh X` | 2-10s | 1 trace |
| Clean | `./build_tests.sh clean` | <1s | Fresh start |

---

See [BUILD_TESTS_GUIDE.md](BUILD_TESTS_GUIDE.md) for detailed command reference and workflows.
