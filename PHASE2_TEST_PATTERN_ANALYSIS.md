## Phase 2 Integration Analysis: Test Scenario Patterns

### Key Patterns Identified from Test Scenarios

#### 1. **Timebase Configuration Pattern** ✓
Used in: `timebase_config.h` + all test scenarios

**Pattern Purpose**: Convert simulation cycles → nanoseconds
```cpp
struct TimebaseConfig {
  uint64_t frequency_hz = 1'000'000'000;  // 1 GHz default
  uint32_t num_cores = 1;
  uint64_t cycle_offset = 0;              // For resuming traces
  uint64_t trace_start_ns = 0;            // Real-world start time
  
  uint64_t CycleToNs(uint64_t cycle) const {
    return (cycle - cycle_offset) * NsPerCycle() + trace_start_ns;
  }
};
```

**Key Insights**:
- Separation of concerns: timing logic isolated
- Flexible frequency specification (Hz, GHz, MHz factory methods)
- Cycle offset enables trace segmentation
- Nanosecond precision for Perfetto compatibility

**MTI Plugin Adaptation**:
- Extract simulator frequency from MTI (typically 1-10 GHz)
- Use cycle_offset to align with simulation start
- Store in MTICorePlugin for all callbacks

---

#### 2. **Multi-Core Track Management** ✓
Used in: `test_scenario_multi_core.cc`, `test_scenario_instruction_heavy.cc`

**Pattern Purpose**: Create per-core, per-event-type tracks

**Track UUID Allocation**:
```
Core 0 Instructions: 0x1000 + 0 = 0x1000
Core 1 Instructions: 0x1000 + 1 = 0x1001
Core 2 Instructions: 0x1000 + 2 = 0x1002
...
Core N Instructions: 0x1000 + N

Core 0 Memory:       0x1100 + 0 = 0x1100
Core 1 Memory:       0x1100 + 1 = 0x1101
...

Interrupts (global): 0x2000
Counters (global):   0x2001
```

**Key Code Pattern**:
```cpp
std::map<uint32_t, uint64_t> core_track_uuids_;  // core_id → UUID

uint64_t AllocateTrackUUID(uint32_t core_id) {
  // Deterministic allocation: 0x1000 + core_id
  return 0x1000 + core_id;
}

// For each event type, create separate track family
uint64_t inst_track_uuid = 0x1000 + evt.core_id;  // INST
uint64_t mem_track_uuid  = 0x1100 + evt.core_id;  // MEM
uint64_t int_track_uuid  = 0x2000;                 // INT (all cores)
```

**MTI Plugin Adaptation**:
- Extract core_id from MTI component path (e.g., "socket0.css0.sysctrl.rse.cpu" → core=0)
- Use same UUID allocation scheme for consistency
- Create tracks lazily on first event from each core
- SetTrackDescriptor() with core-specific names

---

#### 3. **Event Buffering and Emission** ✓
Used in: `trace_generator.cc::EmitEvents()`

**Pattern Purpose**: Decouple event collection from emission

**Two-Phase Approach**:
```
Phase A (Collection):
  - Accumulate events in vectors
  - Store (timestamp, core_id, event_data)
  - No Perfetto interaction yet

Phase B (Emission):
  - CreateTrackDescriptors() - declare all tracks
  - EmitEvents() - emit via TRACE_EVENT_* macros
  - Sort events by timestamp
  - Emit with explicit simulation time (NOT current time!)
```

**Emission Patterns** (from trace_generator.cc):
```cpp
// INSTANT events (zero-duration):
TRACE_EVENT_INSTANT("category", "name",
                    perfetto::Track(uuid),
                    ns_timestamp,         // Simulation time!
                    "field1", value1,
                    "field2", value2);

// SLICE events (with duration):
TRACE_EVENT_BEGIN("category", "name",
                  perfetto::Track(uuid),
                  ns_begin);              // Simulation time!
TRACE_EVENT_END("category",
                perfetto::Track(uuid),
                ns_end);                  // Simulation time!

// COUNTER events:
TRACE_EVENT_INSTANT("category", "name",
                    perfetto::CounterTrack("counter_name"),
                    ns_timestamp,
                    "value", counter_value);
```

**Key Insight**: ALL timestamps must be simulation time (nanoseconds), NOT wall-clock time!

**MTI Plugin Adaptation**:
- Buffer MTI events in callback (cycle + PC + metadata)
- Only emit to Perfetto in Release() after all events collected
- Convert cycles → nanoseconds using TimebaseConfig
- Sort events by timestamp before emission

---

#### 4. **Perfetto SDK Integration** ✓
Used in: `trace_generator.cc::InitializePerfetto()`, `Finalize()`

**Initialization Pattern**:
```cpp
// Step 1: Define categories (static)
PERFETTO_DEFINE_CATEGORIES(
  perfetto::Category("arm.fastmodels"),
  perfetto::Category("arm.fastmodels.inst"),
  perfetto::Category("arm.fastmodels.mem"),
  perfetto::Category("arm.fastmodels.interrupt")
);

// Step 2: Static storage
PERFETTO_TRACK_EVENT_STATIC_STORAGE();

// Step 3: Initialize once (thread-safe)
std::call_once(perfetto_init_flag, [] {
  perfetto::TracingInitArgs args;
  args.backends = perfetto::kInProcessBackend;
  perfetto::Tracing::Initialize(args);
  perfetto::TrackEvent::Register();
});

// Step 4: Setup tracing session
perfetto::TraceConfig cfg;
cfg.add_buffers()->set_size_kb(16384);  // 16MB buffer
auto* ds_cfg = cfg.add_data_sources()->mutable_config();
ds_cfg->set_name("track_event");
tracing_session_ = perfetto::Tracing::NewTrace();
tracing_session_->Setup(cfg);
tracing_session_->StartBlocking();

// Step 5: Create track descriptors
perfetto::Track track(uuid);
auto desc = track.Serialize();
desc.set_name("My Track Name");
perfetto::TrackEvent::SetTrackDescriptor(track, desc);

// Step 6: Emit events (with simulation timestamps!)
TRACE_EVENT_INSTANT(..., ns_timestamp, ...);

// Step 7: Finalize
perfetto::TrackEvent::Flush();
tracing_session_->StopBlocking();
std::vector<char> trace_data = tracing_session_->ReadTraceBlocking();
```

**MTI Plugin Adaptation**:
- Initialize Perfetto in MTIPerfettoPluginEntry once (plugin load time)
- Start tracing session early (in RegisterSimulation)
- Use same category structure
- Emit events only in Release() (batch)

---

#### 5. **MTI-to-Perfetto Field Mapping**
From integration requirements + test examples:

| MTI Field | Perfetto Field | Code Pattern |
|---|---|---|
| MTI::EventRecord cycle | TracePacket timestamp_ns | `perfetto::TrackEvent(..., ns_timestamp)` |
| PC (from Get<>) | debug_annotation "pc" | `"pc", (int64_t)pc_value` |
| Core ID (component path) | Track UUID | `perfetto::Track(0x1000 + core_id)` |
| Instruction mnemonic | debug_annotation | `"mnem", "ADD"` |
| Memory address | debug_annotation | `"addr", (int64_t)address` |
| Memory size | debug_annotation | `"size", (int64_t)size` |
| Interrupt number | debug_annotation | `"irq", (int64_t)irq_num` |
| Context ID | track descriptor name | For identifying which CPU/core |

---

### Implementation Strategy for Phase 2

#### Architecture Changes Required:

1. **MTICorePlugin class enhancements**:
   - Add TimebaseConfig member
   - Add Perfetto initialization 
   - Add per-core track UUID tracking

2. **MTIPerfettoPlugin class enhancements**:
   - Add event buffer (cycle + PC + core_id)
   - Change OnInstEvent callback to buffer instead of print
   - Add EmitBufferedEvents() method called from Release()

3. **New file: MTIPerfettoTimestampConverter**:
   - Copy TimebaseConfig pattern from tests
   - Implement CycleToNs() conversion
   - Store in singleton or pass through callbacks

4. **New file: MTIPerfettoTrackManager**:
   - Track UUID allocation (0x1000 + core_id pattern)
   - Track descriptor creation
   - Used by both core registration and event emission

#### Workflow:

```
At Plugin Load (RegisterSimulation):
  1. Initialize TimebaseConfig (extract frequency from MTI?)
  2. Initialize Perfetto SDK
  3. Start tracing session
  4. Register separate callbacks per core
  
During Simulation (Callbacks - OnInstEvent):
  1. Extract: timestamp (cycle), PC, core_id
  2. Convert to nanoseconds: ns = (cycle - offset) * ns_per_cycle
  3. Buffer: { ns, pc, core_id, field_name = "Instruction" }
  4. Keep count for progress
  
At Plugin Release (Release):
  1. GetTraceBuffer() → flush buffered data if any
  2. Create track descriptors (Core 0-N)
  3. Emit all buffered events to Perfetto:
     TRACE_EVENT_INSTANT("arm.fastmodels.inst", "Instruction",
                         Track(0x1000 + core_id),
                         ns, "pc", pc_value)
  4. perfetto::TrackEvent::Flush()
  5. Stop tracing session
  6. Write to perfetto_trace.pftrace
```

#### Event Buffer Design:

```cpp
struct BufferedEvent {
  uint64_t ns;           // Nanoseconds (converted from cycle)
  uint64_t pc;           // Instruction pointer
  uint32_t core_id;      // Core identifier
  std::string event_name;// "Instruction" for INST source
};

std::vector<BufferedEvent> event_buffer_;
std::map<uint32_t, uint64_t> core_track_uuids_;  // core_id → UUID
std::mutex buffer_mutex_;  // For thread-safe buffering (if needed)
```

---

### Phase 2 Checklist

- [ ] Copy TimebaseConfig from tests/common to main plugin code
- [ ] Create MTIPerfettoTimestampConverter class
- [ ] Create MTIPerfettoTrackManager class  
- [ ] Update MTICorePlugin to initialize Perfetto SDK
- [ ] Update MTIPerfettoPlugin to buffer events
- [ ] Modify OnInstEvent callback to buffer instead of print
- [ ] Implement EmitBufferedEvents() method
- [ ] Update Release() to emit events to Perfetto
- [ ] Test with single-core INST source
- [ ] Test with multi-core INST sources
- [ ] Verify output trace file generation
- [ ] Validate in Perfetto UI

---

## Code Example: How to Adapt Patterns

### Pattern 1: Buffering in Callback
```cpp
// In OnInstEvent callback (called synchronously during simulation):
void OnInstEvent(const MTI::EventRecord* record) {
  uint64_t cycle = record->GetSimulationTime();
  uint64_t pc = record->Get<uint64_t>(event_class, pc_index);
  
  // Convert to nanoseconds
  uint64_t ns = TimebaseConfig::Global()->CycleToNs(cycle);
  
  // Buffer (append is fast, so suitable for callbacks)
  {
    std::lock_guard<std::mutex> lock(buffer_mutex_);
    event_buffer_.push_back({ns, pc, core_id, "Instruction"});
  }
}
```

### Pattern 2: Emission in Release
```cpp
// In Release() (called after simulation stops):
void Release() {
  // Step 1: Create track descriptors
  for (uint32_t core_id : GetAllCores()) {
    uint64_t uuid = 0x1000 + core_id;
    perfetto::Track track(uuid);
    auto desc = track.Serialize();
    desc.set_name("Core " + std::to_string(core_id) + " - Instructions");
    perfetto::TrackEvent::SetTrackDescriptor(track, desc);
  }
  
  // Step 2: Sort events by timestamp
  std::stable_sort(event_buffer_.begin(), event_buffer_.end(),
                   [](const BufferedEvent& a, const BufferedEvent& b) {
                     return a.ns < b.ns;
                   });
  
  // Step 3: Emit events
  for (const auto& evt : event_buffer_) {
    TRACE_EVENT_INSTANT("arm.fastmodels.inst", evt.event_name,
                        perfetto::Track(0x1000 + evt.core_id),
                        evt.ns,
                        "pc", static_cast<int64_t>(evt.pc));
  }
  
  // Step 4: Finalize
  perfetto::TrackEvent::Flush();
  tracing_session_->StopBlocking();
  
  // Write file
  WriteTraceFile();
}
```

---

## Summary

The test scenarios demonstrate a proven, working pattern for:
1. ✓ Converting simulation cycles → nanoseconds (TimebaseConfig)
2. ✓ Managing multi-core tracks (deterministic UUIDs)
3. ✓ Buffering events for emission (decouple collection from output)
4. ✓ Using Perfetto SDK (TRACE_EVENT_* macros with simulation timestamps)

**Next Steps**: Adapt these patterns into MTI plugin code following the implementation strategy outlined above.
