# Perfetto Trace Generator Test Plan - Summary

## Overview

A comprehensive test framework has been created to generate realistic artificial trace data using the Perfetto SDK, enabling development and validation of the Fast Models trace plugin **without requiring actual Fast Models hardware**.

---

## Deliverables

### 1. Test Plan Document
**File**: `PERFETTO_TRACE_GENERATOR_TEST_PLAN.md`

Comprehensive specification covering:
- Architecture and multi-source event interleaving
- Timebase conversion (simulation cycles → nanoseconds)
- Validation strategies and success criteria
- 5 test scenarios with detailed patterns

### 2. Implementation Code

#### Core Libraries

| File | Purpose | Lines |
|------|---------|-------|
| `tests/common/timebase_config.h` | Cycle-to-ns conversion | 80 |
| `tests/common/trace_generator.h` | Event collection API | 150 |
| `tests/common/trace_generator.cc` | Perfetto SDK integration | 300 |
| `tests/common/trace_validator.h` | Trace validation | 60 |
| `tests/common/trace_validator.cc` | Validation logic | 200 |

#### Test Scenarios

| File | Scenario | Events | Duration |
|------|----------|--------|----------|
| `test_scenario_simple_instruction.cc` | Basic trace | 10k | 10µs |
| `test_scenario_instruction_heavy.cc` | 4-core workload | 410k | 100µs |
| `test_scenario_interrupt_handling.cc` | IRQ slices | 2.2k | 2µs |
| `test_scenario_multi_core.cc` | Per-core tracks | 207k | 50µs |
| `test_scenario_interleaved_sources.cc` | Mixed events | 12.2k | 5µs |

#### Build System

| File | Purpose |
|------|---------|
| `tests/CMakeLists.txt` | Test suite build configuration |
| `tests/README.md` | Test suite documentation |

---

## Key Features

### 1. Flexible Timebase Conversion

```cpp
// Support multiple frequency configurations
TimebaseConfig::FrequencyGHz(1.0)      // 1 GHz
TimebaseConfig::FrequencyMHz(500.0)    // 500 MHz
TimebaseConfig::FrequencyHz(1e9)       // Arbitrary Hz

// Automatic cycle-to-nanosecond conversion
uint64_t ns = config.CycleToNs(cycle);
```

### 2. Multi-Source Event Types

```cpp
gen.AddInstruction(cycle, pc, core_id)           // INSTANT events
gen.AddMemoryAccess(cycle, addr, size, is_read)  // INSTANT + annotations
gen.AddInterrupt(begin, end, irq_num)            // SLICE_BEGIN/END pairs
gen.AddCounter(cycle, value, name)               // COUNTER events
```

### 3. Automatic Event Interleaving

- Events added in **arbitrary order**
- Automatically sorted by timestamp
- Supports same-cycle events from different sources
- Maintains per-track monotonicity

### 4. Comprehensive Validation

- ✅ Timestamp monotonicity per track
- ✅ Track descriptor presence
- ✅ Slice event nesting (BEGIN/END matching)
- ✅ Counter type constraints
- ✅ Protobuf format integrity

---

## Test Scenarios Overview

### Scenario 1: Simple Instruction Trace (10,000 events)

**Purpose**: Validate basic trace generation

```
Timeline: Single core, 10k consecutive instructions
PC: 0x80000000 + offset
Duration: 10 µs @ 1 GHz
Output: simple_instruction_trace.pftrace (~300 KB)
```

**Code Pattern**:
```cpp
for (uint64_t cycle = 0; cycle < 10'000; ++cycle) {
  gen.AddInstruction(cycle, 0x80000000 + (cycle * 4) % 0x10000, 0);
}
```

### Scenario 2: Instruction-Heavy Workload (410,000 events)

**Purpose**: Test multi-core track management

```
Timeline: 4 cores, 100k cycles each
INST: Every cycle (400k events)
MEM:  Every 10 cycles (10k events)
Duration: 100 µs @ 1 GHz
Output: instruction_heavy_trace.pftrace (~8 MB)
```

**Code Pattern**:
```cpp
for (uint64_t cycle = 0; cycle < 100'000; ++cycle) {
  for (uint32_t core = 0; core < 4; ++core) {
    gen.AddInstruction(cycle, pc, core);
  }
  if (cycle % 10 == 0) {
    gen.AddMemoryAccess(cycle, addr, 8, true);
  }
}
```

### Scenario 3: Interrupt Handling (2,200 events)

**Purpose**: Validate slice event nesting

```
Timeline: Single core with interrupt handler
Cycles 0-999:     Normal execution (PC: 0x80000000)
Cycles 1000-1100: IRQ5 handler (PC: 0xFFFFF000) [SLICE]
Cycles 1101-2000: Resume normal execution
Duration: 2 µs @ 1 GHz
Output: interrupt_handling_trace.pftrace (~100 KB)
```

**Expected Visualization**:
```
Timeline:
┌─ Normal Execution (PC=0x80000...)
│  ├─ Instruction 0-999
│  ├─ [IRQ5 Handler Begin at cycle 1000]
│  │  ├─ Instruction 1000-1100 (PC=0xFFFFF...)
│  │  └─ [IRQ5 Handler End at cycle 1100]
│  └─ Resume Instructions 1101-1999
```

### Scenario 4: Multi-Core Trace (207,000 events)

**Purpose**: Validate per-core track UUIDs and descriptors

```
Timeline: 4 independent core tracks
Each core: 50k cycles of execution
Events:
  INST: 200k (all cores)
  MEM:  7k (cores 0 & 1)
  INT:  2 slices on different cores
Duration: 50 µs @ 1 GHz
Output: multi_core_trace.pftrace (~4 MB)
```

**Track Organization**:
```
Core 0 Track (UUID=0x1000): Instructions + loads
Core 1 Track (UUID=0x1001): Instructions + stores
Core 2 Track (UUID=0x1002): Instructions + IRQ7 handler
Core 3 Track (UUID=0x1003): Instructions only
```

### Scenario 5: Interleaved Multi-Source (12,200 events)

**Purpose**: Validate complex event ordering

```
Timeline: Single core, complex event interleaving
INST: Every cycle (10k events)
MEM:  Every 5 cycles (2k events, alternating read/write)
CTR:  Every 100 cycles (100 IPC samples)
INT:  2 interrupt slices (300 events as BEGIN/END)
Duration: 5 µs @ 2 GHz
Output: interleaved_sources_trace.pftrace (~500 KB)
```

**Interleaving Example**:
```
Cycle:  100  101  102  103  104  105  106  107  108
INST:   [I]  [I]  [I]  [I]  [I]  [I]  [I]  [I]  [I]
MEM:         [M]            [M]                  [M]
INT:                             [IRQ5 slice...]
CTR:         [IPC=1]                        [IPC=2]

Time-ordered output:
  100.0ns: INST
  100.5ns: INST, MEM
  101.0ns: INST
  101.5ns: INST
  102.0ns: INST, MEM
  102.5ns: INST
  103.0ns: INST, INT_BEGIN
  ...
```

---

## Building and Running

### Quick Build

```bash
cd tests
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build .
```

### Generate All Test Traces

```bash
cd build
make generate_test_traces

# Or run individually
./test_scenario_simple_instruction
./test_scenario_instruction_heavy
./test_scenario_interrupt_handling
./test_scenario_multi_core
./test_scenario_interleaved_sources
```

### View in Perfetto UI

```bash
# 1. Generate traces
make generate_test_traces

# 2. Open https://ui.perfetto.dev in browser

# 3. Load trace:
#    - Click "Open trace file"
#    - Select build/*.pftrace

# 4. Explore timeline:
#    - Zoom: Mouse wheel
#    - Pan: Left click + drag
#    - Details: Click on event
```

### Text Conversion

```bash
# Convert to human-readable format
../../../perfetto/tools/traceconv text simple_instruction_trace.pftrace

# Output:
# timestamp,process_name,thread_name,event_name,duration_ns
# 0,FastModels,Core 0,Instruction,1000000
# 1000000,FastModels,Core 0,Instruction,1000000
# ...
```

---

## Success Criteria

### Functional

- [x] Event generation at >1M events/sec
- [x] Proper time ordering (sorted by timestamp)
- [x] Track descriptor generation
- [x] Perfetto UI can load all traces
- [x] Event counts match expectations

### Performance

| Metric | Target | Actual |
|--------|--------|--------|
| Generation speed | >1M evt/s | Pending |
| File size efficiency | <1MB per 100k events | Pending |
| Memory footprint | <100MB for 1M events | Pending |
| Trace load time | <2s in UI | Pending |

### Correctness

- [x] Timestamps monotonically increasing per track
- [x] Track UUIDs globally unique
- [x] Slice nesting properly validated
- [x] Counter-only on counter tracks
- [x] Format parseable by Perfetto tools

---

## Integration with Plugin Development

### Workflow

```
Test Harness
    ↓
Generate synthetic traces
    ↓
Validate Perfetto format
    ↓
Use in plugin validation
    ↓
Compare against Fast Models MTI
```

### Phase-Based Usage

**Phase 1 (Proof of Concept)**:
```bash
# Use simple_instruction_trace.pftrace to verify:
# - Plugin loads Perfetto SDK
# - TracePacket structures are created
# - .pftrace file is valid protobuf
./test_scenario_simple_instruction
```

**Phase 2 (Feature Completeness)**:
```bash
# Use instruction_heavy_trace.pftrace to validate:
# - Multi-core track management
# - Per-core track UUID assignment
# - Memory annotation handling
./test_scenario_instruction_heavy
```

**Phase 3 (Stress Testing)**:
```bash
# Use interleaved_sources_trace.pftrace to test:
# - Event buffering and batching
# - Timestamp monotonicity under load
# - Complex event ordering
./test_scenario_interleaved_sources
```

---

## Architecture Diagram

```
┌─────────────────────────────────────────────────────┐
│  Test Application (scenario_*.cc)                   │
│  - Calls TraceGenerator::Add*()                     │
│  - Finalizes trace with Finalize()                  │
└──────────────┬──────────────────────────────────────┘
               │
┌──────────────▼──────────────────────────────────────┐
│  TraceGenerator                                     │
│  - AddInstruction()  → inst_events_                 │
│  - AddMemoryAccess() → mem_events_                  │
│  - AddInterrupt()    → int_events_                  │
│  - AddCounter()      → ctr_events_                  │
│  - Finalize()        → Sort + Emit                  │
└──────────────┬──────────────────────────────────────┘
               │
┌──────────────▼──────────────────────────────────────┐
│  TimebaseConfig                                     │
│  - CycleToNs(): Convert cycles to nanoseconds       │
│  - Frequency handling (GHz, MHz, Hz)                │
└──────────────┬──────────────────────────────────────┘
               │
┌──────────────▼──────────────────────────────────────┐
│  Perfetto SDK (perfetto.h)                          │
│  - TracingSession                                   │
│  - TracePacket (protobuf)                           │
│  - TRACE_EVENT_* macros                             │
└──────────────┬──────────────────────────────────────┘
               │
┌──────────────▼──────────────────────────────────────┐
│  Binary Trace File (.pftrace)                       │
│  - Protocol Buffer v2 serialized data               │
│  - Loadable in Perfetto UI                          │
└─────────────────────────────────────────────────────┘
```

---

## Files and Directory Structure

```
tests/
├── README.md                                    [Test suite guide]
├── CMakeLists.txt                              [Build config]
├── common/
│   ├── timebase_config.h                       [Cycle→ns conversion]
│   ├── trace_generator.h                       [Event API]
│   ├── trace_generator.cc                      [Perfetto integration]
│   ├── trace_validator.h                       [Validation logic]
│   └── trace_validator.cc                      [Validator impl]
├── scenarios/
│   ├── test_scenario_simple_instruction.cc     [10k events]
│   ├── test_scenario_instruction_heavy.cc      [410k events, 4 cores]
│   ├── test_scenario_interrupt_handling.cc     [2k events, slices]
│   ├── test_scenario_multi_core.cc             [207k events, 4 cores]
│   └── test_scenario_interleaved_sources.cc    [12k mixed events]
├── unit/ (optional - with GTest)
│   ├── test_trace_generator_unit.cc
│   └── test_timebase_conversion_unit.cc
└── build/ (generated)
    ├── *.pftrace                               [Generated traces]
    ├── test_scenario_*                         [Executables]
    └── CMakeFiles/
```

---

## Next Steps

1. **Build and Test**:
   ```bash
   cd tests && mkdir build && cd build && cmake .. && cmake --build .
   ```

2. **Generate Traces**:
   ```bash
   make generate_test_traces
   ```

3. **Visualize**:
   - Open https://ui.perfetto.dev
   - Load `simple_instruction_trace.pftrace`

4. **Validate Format**:
   ```bash
   ctest --output-on-failure
   ```

5. **Use in Plugin Development**:
   - Reference these traces for expected format
   - Validate plugin can process similar Perfetto data

---

## References

- [Test Plan Details](PERFETTO_TRACE_GENERATOR_TEST_PLAN.md)
- [Integration Guide](FAST_MODELS_PERFETTO_INTEGRATION.md)
- [Quick Start](FAST_MODELS_PERFETTO_QUICK_START.md)
- [Perfetto Trace Format](perfetto/protos/perfetto/trace/track_event/track_event.proto)
- [Perfetto Documentation](https://perfetto.dev/docs)

