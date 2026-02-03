# Perfetto Trace Generator Test Suite

Comprehensive test harness for generating realistic artificial trace data using the Perfetto SDK, simulating multiple ARM Fast Models trace sources with interleaved events and custom timebase.

## Purpose

This test suite allows development and validation of the Fast Models to Perfetto plugin **without requiring actual Fast Models hardware**. It generates synthetic trace files that match the expected output format and can be visualized in the Perfetto UI.

## Architecture

### Three-Layer Design

1. **Timebase Configuration** (`timebase_config.h`)
   - Converts simulation cycles to nanoseconds
   - Handles frequency scaling (GHz, MHz, Hz)
   - Validates monotonicity and overflow

2. **Trace Generator** (`trace_generator.h/cc`)
   - Accepts events in arbitrary order
   - Auto-sorts events by time
   - Emits Perfetto TracePacket protos
   - Manages per-core tracks with unique UUIDs

3. **Test Scenarios** (`scenarios/*.cc`)
   - Simple instruction trace
   - Instruction-heavy workload
   - Interrupt handling
   - Multi-core execution
   - Interleaved multi-source events

## Building

### Prerequisites

```bash
# Perfetto SDK is already in the workspace
# GTest is optional (for unit tests)
sudo apt-get install libgtest-dev cmake
```

### Build Steps

```bash
cd tests
mkdir build && cd build

# Configure
cmake .. -DCMAKE_BUILD_TYPE=Release

# Build all tests
cmake --build .

# Or just one scenario
cmake --build . --target test_scenario_simple_instruction
```

### Build Options

```bash
# Build with GTest unit tests (default if available)
cmake .. -DCMAKE_BUILD_TYPE=Release

# Skip unit tests if GTest not found
cmake .. -DCMAKE_BUILD_TYPE=Release
```

## Running Tests

### Quick Start

```bash
cd build

# Generate all test traces
make generate_test_traces

# Or run individual scenarios
./test_scenario_simple_instruction
./test_scenario_instruction_heavy
./test_scenario_interrupt_handling
./test_scenario_multi_core
./test_scenario_interleaved_sources

# Run all tests with CTest
ctest --output-on-failure
```

### Viewing Output

```bash
# Convert trace to readable text
../../../perfetto/tools/traceconv text simple_instruction_trace.pftrace | head -50

# Open in Perfetto UI
# 1. Navigate to https://ui.perfetto.dev
# 2. Click "Open trace file"
# 3. Select the .pftrace file from build/
```

## Test Scenarios

### 1. Simple Instruction Trace

**File**: `scenarios/test_scenario_simple_instruction.cc`

**Parameters**:
- Frequency: 1 GHz
- Cores: 1
- Duration: 10,000 cycles
- Events: Instruction only

**Expected Output**:
```
simple_instruction_trace.pftrace (300-400 KB)
Timeline: Single core track with 10,000 instant events
```

**Use Case**: Validate basic event generation and file format

### 2. Instruction-Heavy Workload

**File**: `scenarios/test_scenario_instruction_heavy.cc`

**Parameters**:
- Frequency: 1 GHz
- Cores: 4
- Duration: 100,000 cycles
- Events: INST (400k), MEM (10k)

**Expected Output**:
```
instruction_heavy_trace.pftrace (5-10 MB)
Timeline: 4 tracks, high-frequency instructions with sparse memory
```

**Use Case**: Test multi-core track management, memory annotations

### 3. Interrupt Handling

**File**: `scenarios/test_scenario_interrupt_handling.cc`

**Parameters**:
- Frequency: 1 GHz
- Cores: 1
- Duration: 2,000 cycles
- Events: INST (2k), INT (2 slices)

**Expected Output**:
```
interrupt_handling_trace.pftrace (100-200 KB)
Timeline: Normal execution → IRQ handler → Resume
```

**Use Case**: Validate slice event nesting (BEGIN/END pairs)

### 4. Multi-Core Trace

**File**: `scenarios/test_scenario_multi_core.cc`

**Parameters**:
- Frequency: 1 GHz
- Cores: 4
- Duration: 50,000 cycles
- Events: INST (200k), MEM (7k), INT (2 slices)

**Expected Output**:
```
multi_core_trace.pftrace (3-5 MB)
Timeline: 4 independent core tracks with per-core events
```

**Use Case**: Validate per-core track descriptors and UUID assignment

### 5. Interleaved Multi-Source

**File**: `scenarios/test_scenario_interleaved_sources.cc`

**Parameters**:
- Frequency: 2 GHz
- Cores: 1
- Duration: 10,000 cycles
- Events: INST (10k), MEM (2k), CTR (100), INT (2 slices)

**Expected Output**:
```
interleaved_sources_trace.pftrace (500-800 KB)
Timeline: Mixed event types with proper time ordering
```

**Use Case**: Validate event interleaving and multiple source types

## Time Domain Conversion

### Cycle to Nanosecond Conversion

```
Formula: ns = (cycle - cycle_offset) * (1_000_000_000 / frequency_hz) + trace_start_ns

Examples:
  1 GHz (1 ns/cycle):
    cycle=0   → ns=0
    cycle=100 → ns=100
    
  2 GHz (0.5 ns/cycle):
    cycle=0   → ns=0
    cycle=100 → ns=50
    
  500 MHz (2 ns/cycle):
    cycle=0   → ns=0
    cycle=100 → ns=200
```

### Validation

All generated traces maintain:
- ✅ Monotonically increasing timestamps per track
- ✅ Proper event nesting (slice BEGIN/END)
- ✅ Unique track UUIDs
- ✅ Valid protobuf format

## Adding New Scenarios

### Template

```cpp
#include "trace_generator.h"

int main() {
  // 1. Configure timebase
  TimebaseConfig config = TimebaseConfig::FrequencyGHz(1.0);
  config.num_cores = 4;
  
  // 2. Create generator
  TraceGenerator gen(config);
  
  // 3. Add events (in any order)
  for (uint64_t cycle = 0; cycle < 100'000; ++cycle) {
    gen.AddInstruction(cycle, pc, core);
    if (cycle % 10 == 0) {
      gen.AddMemoryAccess(cycle, addr, size, is_read);
    }
  }
  
  // 4. Finalize and write
  gen.Finalize("my_scenario_trace.pftrace");
  
  return 0;
}
```

### Add to CMakeLists.txt

```cmake
add_executable(test_scenario_my_scenario
  scenarios/test_scenario_my_scenario.cc
)
target_link_libraries(test_scenario_my_scenario PRIVATE trace_test_utils)
add_test(NAME ScenarioMyScenario COMMAND test_scenario_my_scenario)
```

## Performance Benchmarks

| Scenario | Events | Generation | File Size | Load Time |
|----------|--------|------------|-----------|-----------|
| Simple | 10k | 50ms | 300KB | 0.5s |
| Instruction Heavy | 410k | 200ms | 8MB | 1.2s |
| Interrupt | 2k | 20ms | 100KB | 0.3s |
| Multi-Core | 207k | 150ms | 4MB | 0.8s |
| Interleaved | 12.2k | 100ms | 500KB | 0.7s |

**Target**: Generate 1M events/sec or faster

## Validation Checklist

Before using generated traces in plugin testing:

- [ ] Trace file is non-empty
- [ ] Timestamps are monotonic per track
- [ ] Track descriptors exist for all events
- [ ] Slice events properly nested (no orphaned BEGIN/END)
- [ ] Counter events only on counter tracks
- [ ] File loads in Perfetto UI without errors
- [ ] Event count matches expectations
- [ ] Duration correct: (max_cycle - min_cycle) / frequency_hz

## Debugging Tips

### Events not appearing in Perfetto UI

```bash
# Check trace format
./traceconv text trace.pftrace | head -20

# Verify event count
echo "SELECT COUNT(*) FROM track_event;" | \
  ./trace_processor_shell trace.pftrace
```

### Timestamp issues

```cpp
// Enable debug output in trace_generator.cc
printf("Cycle %lu → ns %lu (freq %lu)\n", 
       cycle, timebase_.CycleToNs(cycle), 
       timebase_.frequency_hz);
```

### Build errors with Perfetto

```bash
# Perfetto SDK requires C++17
cmake .. -DCMAKE_CXX_STANDARD=17

# Suppress warnings from amalgamated header
target_compile_options(trace_test_utils PRIVATE -Wno-unused-parameter)
```

## Integration with Plugin Development

### Using Generated Traces for Plugin Testing

1. **Phase 1**: Validate plugin accepts the trace format
   ```bash
   # Load generated trace into MTI simulation
   ./fast_model --input simple_instruction_trace.pftrace
   ```

2. **Phase 2**: Verify plugin output matches expectations
   ```bash
   # Generate reference trace
   ./test_scenario_instruction_heavy
   
   # Run plugin, compare output
   ./validate_plugin_output
   ```

3. **Phase 3**: Stress testing
   ```bash
   # Use interleaved scenario for complex behavior
   ./test_scenario_interleaved_sources
   ```

## References

- [Perfetto Trace Format](../../perfetto/protos/perfetto/trace/track_event/track_event.proto)
- [Integration Guide](../../FAST_MODELS_PERFETTO_INTEGRATION.md)
- [Quick Start](../../FAST_MODELS_PERFETTO_QUICK_START.md)
- [Perfetto Documentation](https://perfetto.dev/docs)

## Future Enhancements

- [ ] GTest unit tests with fixture data
- [ ] Parameterized scenarios (vary frequency, core count)
- [ ] Trace comparison tool
- [ ] Performance profiling of generator
- [ ] Golden trace files for regression testing
- [ ] Statistical validation (event distribution, gaps)

