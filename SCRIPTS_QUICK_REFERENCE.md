# Test Harness Scripts - Quick Reference Card

## 🎯 One-Command Start
```bash
./scripts/all.sh
```
Builds → Tests → Generates traces in one command.

---

## 📋 Script Commands at a Glance

### `build_tests.sh` - Compile Test Harness
```bash
./build_tests.sh              # Release build (default)
./build_tests.sh debug        # Debug mode (symbols)
./build_tests.sh clean        # Remove build/
./build_tests.sh cleanall     # Complete cleanup
./build_tests.sh help         # Show all options
```

### `run_tests.sh` - Execute Tests  
```bash
./run_tests.sh                # Run all tests
./run_tests.sh verbose        # Verbose output
./run_tests.sh test simple_instruction    # Single test
./run_tests.sh list           # List all tests
./run_tests.sh help           # Show all options
```

### `generate_traces.sh` - Create Traces
```bash
./generate_traces.sh          # Generate all traces
./generate_traces.sh simple_instruction   # Single scenario
./generate_traces.sh list     # List scenarios
./generate_traces.sh stats    # File sizes
./generate_traces.sh help     # Show all options
```

### `scripts/all.sh` - Full Workflow
```bash
./scripts/all.sh              # Build → Test → Trace
./scripts/all.sh debug        # Debug variant
```

---

## 🔄 Common Workflows

### First Time Setup
```bash
./scripts/all.sh
```
**Result**: Fully built, tested, traces generated

### During Development
```bash
./build_tests.sh                      # Once after code changes
./run_tests.sh                        # Repeatedly while developing
./generate_traces.sh                  # When ready to visualize
```

### Debug Specific Scenario
```bash
./build_tests.sh debug
./run_tests.sh test interrupt_handling
./generate_traces.sh interrupt_handling
gdb ./tests/build/test_scenario_interrupt_handling
```

### Clean Rebuild
```bash
./build_tests.sh cleanall
./scripts/all.sh
```

### Continuous Integration
```bash
#!/bin/bash
set -e
./scripts/all.sh > /tmp/build.log 2>&1
echo "✓ All tests passed"
```

---

## 📊 Test Scenarios (5 Total)

| Name | Events | Cores | Purpose |
|------|--------|-------|---------|
| `simple_instruction` | 10k | 1 | Baseline |
| `instruction_heavy` | 410k | 4 | Multi-core stress |
| `interrupt_handling` | 2.2k | 1 | Handler slices |
| `multi_core` | 207k | 4 | Per-core validation |
| `interleaved_sources` | 12.2k | 1 | Mixed events |

---

## 🗂️ Output Locations

```
tests/build/
├── test_scenario_*              ← Compiled executables
└── *.pftrace                    ← Generated trace files
```

**Trace files**:
- `simple_instruction_trace.pftrace` (~300 KB)
- `instruction_heavy_trace.pftrace` (~8 MB)
- `interrupt_handling_trace.pftrace` (~100 KB)
- `multi_core_trace.pftrace` (~4 MB)
- `interleaved_sources_trace.pftrace` (~500 KB)

---

## ✅ Prerequisites Verified

The scripts automatically check for:
- ✓ cmake (3.13+)
- ✓ Build system (ninja or make)
- ✓ C++ compiler (clang++ or g++)
- ✓ Perfetto SDK

If any are missing, the script will tell you exactly what to install.

---

## 🎬 Next Steps After Building

1. **Upload to Perfetto UI**
   - Go to https://ui.perfetto.dev
   - Click "Open trace file"
   - Select from `tests/build/*.pftrace`

2. **Convert to Text**
   ```bash
   perfetto/tools/traceconv text tests/build/simple_instruction_trace.pftrace
   ```

3. **Query with SQL**
   ```bash
   perfetto/tools/trace_processor_shell tests/build/simple_instruction_trace.pftrace
   # Then in the SQL shell:
   > SELECT COUNT(*) FROM track_event;
   ```

---

## 🔧 Troubleshooting

### "cmake not found"
```bash
# Ubuntu/Debian
sudo apt-get install cmake

# macOS
brew install cmake
```

### "Perfetto SDK not found"
Build or copy:
```bash
# Option 1: Copy from Perfetto build
cp perfetto/sdk/perfetto.h sdk/

# Option 2: Build Perfetto (see DEVELOPMENT_ROADMAP.md)
./build_perfetto.sh
```

### Tests fail
```bash
./run_tests.sh verbose    # See detailed output
```

### No trace files
```bash
./run_tests.sh            # Verify tests pass first
./generate_traces.sh      # Then generate
```

---

## ⏱️ Typical Times

| Operation | Time |
|-----------|------|
| `build_tests.sh` (first) | 30-60s |
| `build_tests.sh` (incremental) | 5-15s |
| `run_tests.sh` (all) | 10-30s |
| `generate_traces.sh` (all) | 15-45s |
| `scripts/all.sh` (complete) | 60-120s |

---

## 📖 Full Documentation

- [BUILD_TESTS_GUIDE.md](BUILD_TESTS_GUIDE.md) - Detailed commands
- [SCRIPTS_ARCHITECTURE.md](SCRIPTS_ARCHITECTURE.md) - Visual architecture
- [tests/README.md](tests/README.md) - Test harness guide
- [INDEX.md](INDEX.md) - Complete project index

---

## 💡 Pro Tips

**Tip 1**: Use `scripts/all.sh` for initial setup, then individual scripts during development
```bash
./scripts/all.sh                  # Initial: ~120s
./build_tests.sh                  # Changes: ~10s
./run_tests.sh test simple_instruction  # Verify: ~2s
```

**Tip 2**: Run tests in verbose mode to debug
```bash
./run_tests.sh verbose
```

**Tip 3**: Check trace sizes before visualizing
```bash
./generate_traces.sh stats
```

**Tip 4**: Clean rebuild on strange errors
```bash
./build_tests.sh cleanall
./scripts/all.sh
```

**Tip 5**: Use git to track changes
```bash
git add tests/scenarios/
git commit -m "Updated test scenario"
./build_tests.sh
./run_tests.sh
```

---

**Most Used Commands**:
```bash
./scripts/all.sh                # One-time setup
./build_tests.sh                # After code changes
./run_tests.sh                  # Verify functionality
./generate_traces.sh            # Create visualizations
```

**Remember**: Each script is independent and can be run in any order!
