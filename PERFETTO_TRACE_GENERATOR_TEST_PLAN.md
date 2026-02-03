# Perfetto Trace Generator Test Plan

## Overview

This test harness generates realistic artificial trace data using the Perfetto SDK, simulating multiple ARM Fast Models trace sources with interleaved events and custom timebase (FastModels simulation clock).

**Objectives**:
1. Validate Perfetto proto structure for Fast Models events
2. Test multi-source event interleaving
3. Verify timestamp monotonicity and timebase conversion
4. Provide reference traces for plugin development
5. Enable development without real Fast Models hardware

---

## Architecture

### 1. Simulation Timeline Model

**Time Domain**: FastModels Cycle Counter → Perfetto Nanoseconds

```
Simulation Clock (cycles):
  0 ─────────────────────→ 1,000,000 cycles
  
Conversion:
  - CPU Frequency: 1 GHz (configurable)
  - ns_per_cycle = 1_000_000_000 / frequency_hz
  - perfetto_ns = (sim_cycle - cycle_base) * ns_per_cycle + trace_start_ns
  
Example at 1 GHz:
  cycle=0 → ns=0
  cycle=100 → ns=100 (1 ns per cycle)
  cycle=1000 → ns=1000
```

### 2. Multi-Source Event Types

**Sources** (mimicking MTI TraceSource):

| Source | Events | Frequency | Purpose |
|--------|--------|-----------|---------|
| INST | Instruction execution | Every cycle | Basic timeline |
| MEM | Memory access | Intermittent | Load/store patterns |
| INT | Interrupt events | Sparse | Exception handling |
| CTR | Performance counters | Periodic samples | IPC, cache stats |

### 3. Event Interleaving Strategy

**Realistic Pattern**:
```
Cycle:  100  101  102  103  104  105  106  107  108
INST:   [I1] [I2] [I3] [I4] [I5] [I6] [I7] [I8] [I9]
MEM:          [M1]           [M2]                [M3]
INT:                                 [INT1]
CTR:          [C1]                                   [C2]

Result (time-ordered):
  100ns: INST(I1)
  101ns: INST(I2), MEM(M1)
  102ns: INST(I3)
  103ns: INST(I4)
  104ns: INST(I5), MEM(M2)
  105ns: INST(I6)
  106ns: INST(I7), INT(INT1)
  107ns: INST(I8)
  108ns: INST(I9), MEM(M3), CTR(C2)
```

---

## Test Implementation Plan

### Phase 1: Basic Single-Source Trace (No Interleaving)

**Goal**: Validate basic Perfetto proto structure

**Test Case**: `test_simple_instruction_trace`
- Generate 1000 instruction events
- All on single "Core 0" track
- Consecutive cycles with 1 ns/cycle timebase
- Output: `test_simple_instruction_trace.pftrace`

**Code Structure**:
```cpp
class TraceGenerator {
 public:
  TraceGenerator(const TraceGeneratorConfig& config);
  
  // Add single events
  void AddInstruction(uint64_t cycle, uint64_t pc, uint32_t core_id);
  void AddMemoryAccess(uint64_t cycle, uint64_t address, uint32_t size, bool is_read);
  void AddInterrupt(uint64_t cycle_begin, uint64_t cycle_end, uint32_t irq_num);
  void AddCounter(uint64_t cycle, uint64_t value);
  
  // Finalize and write
  void Finalize(const std::string& output_path);
};

struct TraceGeneratorConfig {
  uint64_t frequency_hz = 1'000'000'000;  // 1 GHz
  uint32_t num_cores = 1;
  uint64_t trace_duration_cycles = 1'000'000;
  std::string output_path = "trace.pftrace";
};
```

### Phase 2: Multi-Core with Per-Core Tracks

**Goal**: Test track UUID assignment and per-core organization

**Test Case**: `test_multi_core_trace`
- 4 cores simulated
- Instructions interleaved across cores
- Proper track descriptors with core names
- Expected visualization: 4 separate tracks on timeline

### Phase 3: Interleaved Multi-Source Events

**Goal**: Test realistic event ordering and type diversity

**Test Case**: `test_interleaved_sources`
- INST events every cycle
- MEM events every 5 cycles (scattered)
- INT events (wrapped slices) at cycles 250-275, 750-760
- CTR samples every 100 cycles
- Validate time-ordering in output

### Phase 4: Timestamp Edge Cases

**Goal**: Validate monotonicity and overflow handling

**Test Cases**:
- `test_clock_wraparound`: 32-bit cycle counter with overflow
- `test_high_frequency_events`: Events within 1ns resolution
- `test_max_duration_trace`: 64-bit cycle counters

---

## Test Scenarios Detail

### Scenario 1: Instruction-Heavy Workload

**Pattern**: Dense instruction trace with sparse memory

```
CPU: 4 cores
Workload: Loop with occasional memory access
Duration: 100,000 cycles
Expected: High-frequency INST track with occasional MEM annotations
```

**Code Pattern**:
```cpp
void GenerateInstructionHeavy(TraceGenerator& gen) {
  for (uint64_t cycle = 0; cycle < 100'000; ++cycle) {
    for (int core = 0; core < 4; ++core) {
      uint64_t pc = 0x80000000 + (cycle * 4) % 0x1000;
      gen.AddInstruction(cycle, pc, core);
    }
    
    // Memory access every 10 instructions
    if (cycle % 10 == 0) {
      uint64_t addr = 0xA0000000 + (cycle * 8) % 0x10000;
      gen.AddMemoryAccess(cycle, addr, 8, true);  // Load
    }
  }
}
```

### Scenario 2: Interrupt Handling

**Pattern**: Instruction trace interrupted, handler execution, resume

```
Timeline:
  Cycle 1000: Normal execution (Core 0)
  Cycle 1001: [IRQ5 BEGIN] Exception entry
  Cycle 1001-1050: Interrupt handler
  Cycle 1051: [IRQ5 END] Return to normal
  Cycle 1052: Resume normal execution
```

**Code Pattern**:
```cpp
void GenerateInterruptScenario(TraceGenerator& gen) {
  // Normal execution
  for (uint64_t cycle = 0; cycle < 1000; ++cycle) {
    gen.AddInstruction(cycle, 0x80000000 + cycle * 4, 0);
  }
  
  // Interrupt: Create SLICE to wrap handler
  gen.AddInterrupt(1001, 1050, 5);  // IRQ5 from cycles 1001-1050
  
  // Handler execution (interleaved with INST)
  for (uint64_t cycle = 1001; cycle <= 1050; ++cycle) {
    gen.AddInstruction(cycle, 0xFFFFF000 + (cycle - 1001) * 4, 0);
  }
  
  // Resume normal
  for (uint64_t cycle = 1051; cycle < 2000; ++cycle) {
    gen.AddInstruction(cycle, 0x80000000 + cycle * 4, 0);
  }
}
```

### Scenario 3: Cache/Performance Counters

**Pattern**: Periodic counter samples with varying values

```
Cycle 0: Counter = 0
Cycle 100: Counter = 45 (instructions per sample)
Cycle 200: Counter = 48
Cycle 300: Counter = 42
...
Expected: Counter track showing variation over time
```

**Code Pattern**:
```cpp
void GenerateCounterScenario(TraceGenerator& gen) {
  // Instructions + counter samples
  for (uint64_t cycle = 0; cycle < 10'000; ++cycle) {
    // 10 instructions per cycle (VLIW-like)
    gen.AddInstruction(cycle, 0x80000000 + cycle * 40, 0);
    
    // Counter sample every 100 cycles
    if (cycle % 100 == 0) {
      uint64_t ipc = 10 + (cycle / 100) % 5;  // Varying IPC
      gen.AddCounter(cycle, ipc);
    }
  }
}
```

---

## Timebase Conversion and Validation

### Conversion Formula

```cpp
struct TimebaseConfig {
  uint64_t frequency_hz;        // CPU frequency
  uint64_t cycle_offset;        // Starting cycle (usually 0)
  uint64_t trace_start_ns;      // Real-world start time (or 0)
  
  uint64_t CycleToNs(uint64_t cycle) const {
    return (cycle - cycle_offset) * 1'000'000'000 / frequency_hz + trace_start_ns;
  }
  
  uint64_t NsToCycle(uint64_t ns) const {
    return (ns - trace_start_ns) * frequency_hz / 1'000'000'000 + cycle_offset;
  }
};
```

### Validation Strategy

```cpp
class TraceValidator {
 public:
  bool Validate(const std::string& trace_file) {
    // 1. Check monotonicity per track
    for (auto& track : tracks_) {
      uint64_t prev_ts = 0;
      for (auto& event : track.events) {
        if (event.timestamp < prev_ts) {
          LOG_ERROR("Timestamp inversion in track %lu: %lu < %lu",
                   track.uuid, event.timestamp, prev_ts);
          return false;
        }
        prev_ts = event.timestamp;
      }
    }
    
    // 2. Check track descriptors exist
    if (!ValidateTrackDescriptors()) return false;
    
    // 3. Check event nesting (slices)
    if (!ValidateSliceNesting()) return false;
    
    // 4. Check counter types
    if (!ValidateCounterTypes()) return false;
    
    return true;
  }
  
 private:
  std::vector<TrackInfo> tracks_;
  
  bool ValidateSliceNesting() {
    for (auto& track : tracks_) {
      std::stack<uint64_t> slice_stack;
      for (auto& event : track.events) {
        if (event.type == TYPE_SLICE_BEGIN) {
          slice_stack.push(event.timestamp);
        } else if (event.type == TYPE_SLICE_END) {
          if (slice_stack.empty()) {
            LOG_ERROR("END without BEGIN");
            return false;
          }
          slice_stack.pop();
        }
      }
      if (!slice_stack.empty()) {
        LOG_ERROR("Unclosed slices");
        return false;
      }
    }
    return true;
  }
  
  bool ValidateCounterTypes() {
    for (auto& track : tracks_) {
      if (track.descriptor.has_counter()) {
        for (auto& event : track.events) {
          if (event.type != TYPE_COUNTER) {
            LOG_ERROR("Non-counter event on counter track");
            return false;
          }
        }
      }
    }
    return true;
  }
};
```

---

## Test Code Structure

### Directory Layout

```
tests/
├── README.md
├── CMakeLists.txt
├── common/
│   ├── trace_generator.h
│   ├── trace_generator.cc
│   ├── trace_validator.h
│   ├── trace_validator.cc
│   └── timebase_config.h
├── unit/
│   ├── test_trace_generator_unit.cc
│   └── test_timebase_conversion_unit.cc
├── scenarios/
│   ├── test_scenario_instruction_heavy.cc
│   ├── test_scenario_interrupt_handling.cc
│   ├── test_scenario_multi_core.cc
│   ├── test_scenario_counters.cc
│   └── test_scenario_interleaved_sources.cc
└── fixtures/
    ├── expected_outputs/
    │   ├── simple_instruction_trace.pftrace
    │   ├── multi_core_trace.pftrace
    │   └── interleaved_sources_trace.pftrace
    └── golden_outputs/
        └── (generated from reference implementation)
```

### CMakeLists.txt Fragment

```cmake
# Test utilities library
add_library(trace_test_utils
  common/trace_generator.cc
  common/trace_validator.cc
)
target_include_directories(trace_test_utils PUBLIC common)
target_link_libraries(trace_test_utils PUBLIC
  perfetto::sdk
  pthread
)

# Unit tests
add_executable(test_trace_generator_unit
  unit/test_trace_generator_unit.cc
)
target_link_libraries(test_trace_generator_unit PRIVATE
  trace_test_utils
  gtest_main
)
add_test(NAME TraceGeneratorUnit COMMAND test_trace_generator_unit)

# Scenario tests
add_executable(test_scenario_instruction_heavy
  scenarios/test_scenario_instruction_heavy.cc
)
target_link_libraries(test_scenario_instruction_heavy PRIVATE
  trace_test_utils
  gtest_main
)
add_test(NAME ScenarioInstructionHeavy COMMAND test_scenario_instruction_heavy)
```

---

## Header File: TraceGenerator

**File**: `tests/common/trace_generator.h`

```cpp
#pragma once

#include "timebase_config.h"
#include "perfetto.h"
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

// Event types matching Perfetto TrackEvent
enum EventType {
  TYPE_INSTANT = 3,
  TYPE_SLICE_BEGIN = 1,
  TYPE_SLICE_END = 2,
  TYPE_COUNTER = 4,
};

// Instruction trace event
struct InstructionEvent {
  uint64_t cycle;
  uint64_t pc;
  uint32_t core_id;
  std::string mnemonic;  // Optional: "ADD", "LOAD", etc.
};

// Memory access event
struct MemoryAccessEvent {
  uint64_t cycle;
  uint64_t address;
  uint32_t size;
  bool is_read;
};

// Interrupt/exception event (slice)
struct InterruptEvent {
  uint64_t cycle_begin;
  uint64_t cycle_end;
  uint32_t irq_number;
  std::string handler_name;
};

// Performance counter sample
struct CounterEvent {
  uint64_t cycle;
  uint64_t value;
  std::string counter_name;
};

class TraceGenerator {
 public:
  explicit TraceGenerator(const TimebaseConfig& config);
  ~TraceGenerator();
  
  // Add events (order doesn't matter - auto-sorted by time)
  void AddInstruction(uint64_t cycle, uint64_t pc, uint32_t core_id = 0,
                     const std::string& mnemonic = "");
  void AddMemoryAccess(uint64_t cycle, uint64_t address, uint32_t size,
                      bool is_read, uint32_t core_id = 0);
  void AddInterrupt(uint64_t cycle_begin, uint64_t cycle_end,
                   uint32_t irq_number,
                   const std::string& handler_name = "");
  void AddCounter(uint64_t cycle, uint64_t value,
                 const std::string& counter_name = "ipc");
  
  // Configuration
  void SetTraceCategory(const std::string& category) {
    trace_category_ = category;
  }
  
  // Finalize and write trace
  void Finalize(const std::string& output_path);
  
  // Get statistics
  size_t GetEventCount() const;
  std::map<std::string, size_t> GetEventCountByType() const;
  
 private:
  TimebaseConfig timebase_;
  std::string trace_category_ = "arm.fastmodels";
  
  std::vector<InstructionEvent> inst_events_;
  std::vector<MemoryAccessEvent> mem_events_;
  std::vector<InterruptEvent> int_events_;
  std::vector<CounterEvent> ctr_events_;
  
  std::unique_ptr<perfetto::TracingSession> tracing_session_;
  std::map<uint32_t, uint64_t> core_track_uuids_;  // core_id -> uuid
  uint64_t counter_track_uuid_;
  
  // Initialization
  void InitializePerfetto();
  void CreateTrackDescriptors();
  void EmitEvents();
  
  // Helper
  uint64_t AllocateTrackUUID(uint32_t core_id);
};
```

---

## Test Case: Instruction Heavy

**File**: `tests/scenarios/test_scenario_instruction_heavy.cc`

```cpp
#include <gtest/gtest.h>
#include "trace_generator.h"
#include "trace_validator.h"
#include <fstream>

class InstructionHeavyScenarioTest : public ::testing::Test {
 protected:
  TimebaseConfig config_{
    .frequency_hz = 1'000'000'000,  // 1 GHz
    .num_cores = 4,
    .trace_duration_cycles = 100'000,
  };
};

TEST_F(InstructionHeavyScenarioTest, GenerateAndValidate) {
  // Generate trace
  TraceGenerator gen(config_);
  
  // 4 cores, high instruction density
  for (uint64_t cycle = 0; cycle < 100'000; ++cycle) {
    for (uint32_t core = 0; core < 4; ++core) {
      uint64_t pc = 0x80000000 + (cycle ^ core) * 4;
      gen.AddInstruction(cycle, pc, core);
    }
    
    // Occasional memory access
    if (cycle % 10 == 0) {
      uint64_t addr = 0xA0000000 + (cycle * 8) % 0x10000;
      gen.AddMemoryAccess(cycle, addr, 8, true);
    }
  }
  
  gen.Finalize("instruction_heavy_trace.pftrace");
  
  // Validate output
  TraceValidator validator;
  EXPECT_TRUE(validator.Validate("instruction_heavy_trace.pftrace"));
  
  // Check event counts
  auto counts = gen.GetEventCountByType();
  EXPECT_GT(counts["INST"], 0);
  EXPECT_GT(counts["MEM"], 0);
}

TEST_F(InstructionHeavyScenarioTest, VerifyTimeOrdering) {
  TraceGenerator gen(config_);
  
  // Add events in random order (generator should sort)
  gen.AddInstruction(1000, 0x80000000, 0);
  gen.AddInstruction(500, 0x80000004, 0);
  gen.AddInstruction(750, 0x80000008, 0);
  gen.AddInstruction(100, 0x8000000C, 0);
  
  gen.Finalize("random_order_trace.pftrace");
  
  TraceValidator validator;
  EXPECT_TRUE(validator.Validate("random_order_trace.pftrace"));
}
```

---

## Running Tests

```bash
# Build tests
mkdir build && cd build
cmake .. -DFM_INSTALL_DIR=/path/to/FastModels
cmake --build . --target test_trace_generator_unit

# Run unit tests
./test_trace_generator_unit

# Run scenario tests
./test_scenario_instruction_heavy
./test_scenario_interrupt_handling
./test_scenario_multi_core_trace
./test_scenario_interleaved_sources

# Run all tests
ctest --output-on-failure

# Validate specific output
./perfetto/tools/traceconv text instruction_heavy_trace.pftrace | head -100
```

---

## Validation Checklist

- [ ] Event count matches input
- [ ] Timestamps monotonically increasing per track
- [ ] Track descriptors present for all tracks
- [ ] Slice events properly nested (BEGIN/END pairs)
- [ ] Counter events only on counter tracks
- [ ] Track UUIDs globally unique
- [ ] Time ordering: INST < MEM < INT by cycle
- [ ] Timebase conversion: cycles → ns is correct
- [ ] Output file is valid protobuf (can load in Perfetto UI)
- [ ] Memory usage reasonable for trace duration

---

## Success Criteria

| Criterion | Target |
|-----------|--------|
| Event generation speed | > 1M events/sec |
| Trace file size | < 1MB for 100k instructions |
| Memory footprint | < 100MB for 1M events in-progress |
| Validation time | < 1s for trace output |
| Perfetto UI load time | < 2s for trace file |
| Timestamp precision | ±1 nanosecond resolution |

