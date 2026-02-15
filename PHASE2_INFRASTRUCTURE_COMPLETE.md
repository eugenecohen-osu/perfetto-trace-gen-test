## Phase 2 Infrastructure Complete ✓

### Objective
Implement event buffering and Perfetto event emission infrastructure, adapting patterns from test scenarios.

---

## What Was Accomplished

### 1. **TimebaseConfig Implementation** ✓

**File**: `TimebaseConfig.h` (header-only)

**Purpose**: Convert simulation cycles to Perfetto nanosecond timestamps

**Key Features**:
- Configurable CPU frequency (Hz/GHz/MHz/KHz)
- Cycle offset for trace segmentation  
- Nanosecond precision conversion: `ns = (cycle - offset) * (1e9 / frequency_hz) + trace_start_ns`
- Factory methods for common frequencies (1 GHz default)
- Full validation support

**Copied From**: `tests/common/timebase_config.h`  
**Status**: ✓ Ready for use in MTI callbacks

---

### 2. **Track Manager Implementation** ✓

**Files**: `MTIPerfettoTrackManager.h/cpp`

**Purpose**: Manage deterministic track UUIDs and descriptive names for Perfetto visualization

**Key Features**:
```cpp
// Deterministic UUID allocation scheme:
GetInstTrackUUID(core_id)    → 0x1000 + core_id
GetMemTrackUUID(core_id)     → 0x1100 + core_id  
GetInterruptTrackUUID()      → 0x2000
GetCounterTrackUUID()        → 0x2001
```

**Method**:
- `RegisterCore()` - Record first appearance of a core
- `GetInstTrackName()` - Generate "Core N - Instructions" name
- `GetMemTrackName()` - Generate "Core N - Memory" name
- `ExtractCoreLabel()` - Parse MTI component path for human-readable names
- `GetRegisteredCores()` - List all cores seen so far

**Example**:  
- Input: `socket0.css0.sysctrl.rse.cpu`
- Output track name: `Core - RSE-CPU - Instructions`
- Output UUID: `0x1000 + core_id`

**Copied From**: `tests/scenarios/test_scenario_multi_core.cc`, `tests/common/trace_generator.cc`  
**Status**: ✓ Integrated into MTIPerfettoPlugin

---

### 3. **Event Buffering Infrastructure** ✓

**File**: `BufferedEvent` struct + `MTIPerfettoPlugin` enhanced

**Purpose**: Decouple event collection (during simulation callbacks) from emission (after simulation ends)

**BufferedEvent Structure**:
```cpp
struct BufferedEvent {
    uint64_t ns;            // Nanoseconds (converted from cycle)
    uint64_t pc;            // Program counter
    uint32_t core_id;       // Core identifier
    std::string event_name; // "Instruction", "Memory", etc.
    std::string source_name;// "INST", "MEMACCESS", "MEMFAULT", etc.
    // Optional fields for richer semantics
    uint64_t metadata;      // Address, interrupt #, etc.
    bool has_metadata;      // Whether metadata populated
};
```

**New Methods in MTIPerfettoPlugin**:
- `BufferEvent()` - Called from MTI callbacks to buffer events
- `EmitBufferedEvents()` - Called from Finalize() to emit buffered events
- `GetBufferedEventCount()` - Query buffer size
- `SetTimebaseConfig()` - Configure cycle→ns conversion
- `GetTrackManager()` - Access track management
- `CreateTrackDescriptors()` - Declare all tracks
- `InitializePerfetto()` - Stub for Phase 2b Perfetto SDK init
- `WriteTraceFile()` - Stub for Phase 2b file writing

**Thread Safety**: Mutex-protected buffer for concurrent callback access

**Copied From**: `tests/common/trace_generator.cc::EmitEvents()`  
**Status**: ✓ Interface complete, Phase 2b will add Perfetto SDK calls

---

### 4. **Event Collection Pattern** ✓

**Pattern**: Callbacks buffer → BufferedEvent → sorted by timestamp → Perfetto emit

**In Callbacks (e.g., OnInstEvent)**:
```cpp
void OnInstEvent(const MTI::EventRecord* record) {
    uint64_t cycle = record->GetSimulationTime();
    uint64_t pc = record->Get<uint64_t>(event_class, pc_index);
    plugin->BufferEvent(cycle, pc, core_id, "Instruction", "INST");
    // That's it! Perfetto interaction deferred to Release()
}
```

**In Release()**:
```cpp
bool Finalize() {
    EmitBufferedEvents();  // Convert cycles→ns, sort, emit to Perfetto
    // ...
}
```

**Status**: ✓ Architecture ready, waiting for Phase 2b Perfetto SDK integration

---

### 5. **Multi-Core Track Management** ✓

**Pattern**: Per-core tracks for each event type, deterministic UUIDs

**Example with 4 cores + 2 event types**:
```
Core 0 Instructions:  0x1000  (UUID 0x1000)
Core 0 Memory:        0x1100  (UUID 0x1100)
Core 1 Instructions:  0x1001  (UUID 0x1001)
Core 1 Memory:        0x1101  (UUID 0x1101)
...
Core 3 Instructions:  0x1003  (UUID 0x1003)  
Core 3 Memory:        0x1103  (UUID 0x1103)
Global Interrupts:    0x2000  (UUID 0x2000)
```

**Advantages**:
- Deterministic allocation matches test scenarios
- Consistent UUIDs across plugin versions
- Separate tracks per core for independent visualization
- Lazy creation (tracks only created for cores that have events)

**Status**: ✓ Fully implemented

---

## Code Structure

### New Files Created:
1. **TimebaseConfig.h** - Header-only, cycle→ns conversion
2. **MTIPerfettoTrackManager.h/cpp** - Track management
3. **PHASE2_TEST_PATTERN_ANALYSIS.md** - Design document

### Modified Files:
1. **MTIPerfettoPlugin.h** - Added BufferedEvent struct, buffering methods
2. **MTIPerfettoPlugin.cpp** - Implemented buffering/emission infrastructure
3. **CMakeLists.txt** - Added new files to build

### Unchanged:
- MTIPerfettoPluginEntry_simple.cpp (Phase 1)
- MTICorePlugin.h/cpp (Phase 1)
- TraceSourceConfig.h/cpp (existing)
- TraceEventCallback.h/cpp (existing)

---

## Build Status

**Plugin Size**: 636 KB (increased from 454 KB in Phase 1)  
**Compilation**: ✓ Success, no errors  
**Plugin Loading**: ✓ Verified with test_plugin_loading  
**Symbol Export**: ✓ GetCAInterface() callable  

```bash
$ ./test_plugin_loading /home/eugene/git/gtp2/perfetto_trace.so
[TEST] ✓ Plugin loaded successfully
[TEST] ✓ GetCAInterface symbol found
[TEST] ✓ GetCAInterface() returned valid interface
[TEST] ✓✓✓ PLUGIN VERIFICATION SUCCESSFUL ✓✓✓
```

---

## Architecture Diagram

```
During Simulation:
┌─────────────────────┐
│  MTI Simulation     │
│  (Running)          │
└──────────┬──────────┘
           │
           │ OnInstEvent() callback
           │ (per instruction)
           ▼
┌─────────────────────────┐
│  BufferEvent()          │
│  ├─ Extract cycle, PC   │
│  ├─ Get core_id         │
│  └─ Lock & append buffer│
└─────────────────────────┘
           │
           ▼ (1,000,000+ events)
     [Event Buffer]
     

After Simulation Stops:
┌──────────────────────────┐
│  Finalize()              │
│  ├─ EmitBufferedEvents() │
│  │  ├─ Sort by ns        │
│  │  ├─ Convert: ns =     │
│  │  │  (cycle-offset)*   │
│  │  │  ns_per_cycle      │
│  │  ├─ Create descriptors│
│  │  └─ Emit via TRACE_*  │
│  ├─ Perfetto::Flush()    │
│  ├─ Stop tracing session │
│  ├─ ReadTraceBlocking()  │
│  └─ WriteTraceFile()     │
└──────────────────────────┘
           │
           ▼
    [perfetto_trace.pftrace]
```

---

## Test Scenario Patterns Adapted

### 1. TimebaseConfig Pattern ✓
- **Source**: `tests/common/timebase_config.h`
- **Adaptation**: Exact copy, used in callbacks for cycle→ns conversion
- **Status**: ✓ Ready

### 2. Multi-Core Track Pattern ✓
- **Source**: `tests/scenarios/test_scenario_multi_core.cc`
- **Adaptation**: Deterministic UUID scheme, per-core tracks
- **Status**: ✓ Implemented in TrackManager

### 3. Event Buffering Pattern ✓
- **Source**: `tests/common/trace_generator.cc::EmitEvents()`
- **Adaptation**: BufferEvent() on collection, EmitBufferedEvents() on emission
- **Status**: ✓ Infrastructure ready, Perfetto SDK calls in Phase 2b

### 4. Event Sorting & Emission ✓
- **Source**: `tests/common/trace_generator.cc`
- **Adaptation**: `std::stable_sort()` by timestamp, sorted emission
- **Status**: ✓ Code pattern ready

---

## Phase 2a Summary

✅ **Complete**: Event buffering infrastructure  
✅ **Complete**: Track management with deterministic UUIDs  
✅ **Complete**: TimebaseConfig for cycle→nanosecond conversion  
✅ **Complete**: Multi-core track support  
✅ **Complete**: Test scenario patterns adapted  

⏳ **Pending Phase 2b**: Perfetto SDK integration  
- Initialize Perfetto::Tracing  
- Create track descriptors via Perfetto API  
- Emit events via TRACE_EVENT_INSTANT/BEGIN/END macros  
- Write trace file output  

---

## Next Steps: Phase 2b - Perfetto SDK Integration

**Files to Modify**:
1. `MTIPerfettoPlugin.cpp::InitializePerfetto()` - Add Perfetto init
2. `MTIPerfettoPlugin.cpp::CreateTrackDescriptors()` - Add SetTrackDescriptor calls
3. `MTIPerfettoPlugin.cpp::EmitBufferedEvents()` - Add TRACE_EVENT_* macros
4. `MTIPerfettoPlugin.cpp::WriteTraceFile()` - Add binary file write
5. `MTICorePlugin.cpp::RegisterSimulation()` - Initialize Perfetto on plugin load

**Dependencies**:
- Perfetto SDK headers available at `/home/eugene/git/gtp2/sdk/perfetto.h` ✓
- Perfetto library available at `/home/eugene/git/gtp2/sdk/lib/libperfetto.so` ✓

**Timeline**: Ready to start Phase 2b implementation

---

## Verification Checklist

- [x] TimebaseConfig implementation verified
- [x] TrackManager implementation verified  
- [x] Event buffering infrastructure implemented
- [x] Plugin compiles without errors
- [x] Plugin loads successfully
- [x] Multi-core track pattern ready
- [x] Test scenario patterns adapted
- [ ] Perfetto SDK initialized (Phase 2b)
- [ ] Track descriptors created (Phase 2b)
- [ ] Events emitted to Perfetto (Phase 2b)
- [ ] Trace file generated (Phase 2b)
- [ ] Output validated in Perfetto UI (Phase 2b)

---

## Commit Status

Ready for commit after Phase 2b completion.
Current state: Infrastructure complete, awaiting Perfetto SDK integration.
