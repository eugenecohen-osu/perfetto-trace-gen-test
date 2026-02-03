# ARM Fast Models + Perfetto Integration Analysis

## Executive Summary

This document provides a comprehensive technical analysis for building a **Fast Models trace plugin that generates Perfetto-compatible traces**. The integration bridges ARM's Model Trace Interface (MTI) with Perfetto's protocol buffer-based trace format.

---

## 1. ARM Fast Models Architecture

### 1.1 Model Trace Interface (MTI) Overview

**Location:** `ARM/FastModelsPortfolio_11.30/include/fmruntime/MTI/`

The MTI is a plugin system that allows models to emit trace events. Key concepts:

- **Plugin Model**: Dynamically loaded `.so`/`.dll` that registers with the Fast Models runtime
- **Event Callbacks**: Register callbacks on trace sources to receive events in real-time
- **Field Masking**: Select which fields to trace (e.g., PC, register values)
- **ValueIndex**: Maps field names to byte offsets in event records

### 1.2 Key MTI Classes and Interfaces

```
PluginFactory (PluginFactory_v1.h)
  └─ Instantiate() → PluginInstance

PluginInstance (PluginInstance.h)
  └─ RegisterSimulation(CAInterface *simulation) → SystemTraceInterface

SystemTraceInterface (SystemTraceInterface_v1.h)
  ├─ GetNumOfTraceComponents()
  └─ GetComponentTrace(index) → ComponentTraceInterface

ComponentTraceInterface (ComponentTraceInterface_v1.h)
  ├─ GetTraceSource(name) → TraceSource
  └─ CreateEventClass(fieldMask) → EventClass

TraceSource
  ├─ GetField(name) → EventFieldType
  └─ CreateEventClass(fieldMask) → EventClass

EventClass
  ├─ RegisterCallback(callback, userData)
  └─ GetValueIndex(fieldName) → ValueIndex

EventRecord (received in callback)
  └─ Get<T>(eventClass, valueIndex) → T value
```

### 1.3 Plugin Entry Point and Registration

**File Reference:** `examples/MTI/SimpleTrace/SimpleTrace.h` and `.cpp`

**C Entry Point (PluginInterface.h):**
```cpp
extern "C" {
    typedef eslapi::CAInterface *(* GetCAInterfaceFunc)();
    PLUGIN_INTERFACE_WEXP eslapi::CAInterface *GetCAInterface();
}
```

**Registration Flow:**
1. Model calls `GetCAInterface()` to retrieve plugin factory
2. Plugin implements `PluginFactory::Instantiate()` to create instances
3. Instance receives simulation interface via `RegisterSimulation()`
4. Instance queries `SystemTraceInterface` to find trace sources
5. Instance creates `EventClass` with field mask (e.g., `1 << PC_field_index`)
6. Instance registers callback: `eventClass->RegisterCallback(thunk, this)`
7. Callback invoked for each event matching the mask

### 1.4 Event Data Structure

**EventRecord** format (MTI_ext.h patterns):
```cpp
// Raw event record with timestamp and field values
struct MTI::EventRecord {
    // Accessed via Get<T>(eventClass, valueIndex)
    // Field offsets determined by EventClass
};

// Common fields:
- PC (Program Counter): uint32_t or uint64_t
- Register values: uint32_t/uint64_t
- Memory addresses
- Instruction timing
```

### 1.5 Available Trace Sources

**From codebase patterns (SimpleTrace.cpp):**
- **"INST"**: Instruction execution trace
  - Fields: PC, instruction, exception flags
  - Available on all cores
  
- **Other sources** (from examples):
  - "CallTrace": Function call/return events
  - "GenericCounter": Performance counters
  - "ITM": Instrumentation Trace Macrocell

---

## 2. Perfetto SDK Architecture

### 2.1 Perfetto Trace Format Overview

**Location:** `perfetto/include/perfetto/tracing/`

Perfetto uses Protocol Buffers v2 for efficient trace encoding. Key concepts:

- **TrackEvent**: Primary event type for timeline data
- **TracePacket**: Container for events with timestamp
- **DataSource**: Custom producer of trace data
- **Track/TrackDescriptor**: Logical trace lanes (threads, processes, etc.)
- **Interning**: Deduplicates repeated strings (categories, names)

### 2.2 Core Perfetto Classes

```
Tracing (Static)
  ├─ Initialize(args)
  ├─ NewTrace() → TracingSession
  └─ RegisterDataSource<DataSource>()

TracingSession
  ├─ Setup(TraceConfig)
  ├─ StartBlocking()
  ├─ StopBlocking()
  └─ ReadTraceBlocking() → vector<char>

DataSource (derive from this)
  ├─ OnSetup(SetupArgs)
  ├─ OnStart(StartArgs)
  ├─ OnStop(StopArgs)
  └─ OnFlush(FlushArgs)

TrackEvent
  ├─ type: TYPE_SLICE_BEGIN/END, TYPE_INSTANT, TYPE_COUNTER
  ├─ categories[]: uint64_t (interned) or string
  ├─ name: uint64_t (interned) or string
  ├─ track_uuid: uint64_t
  └─ timestamp: int64_t (nanoseconds)

TraceWriter (obtained from DataSource context)
  └─ NewTracePacket() → MessageHandle<TracePacket>
```

### 2.3 TrackEvent Proto Definition

**Location:** `perfetto/protos/perfetto/trace/track_event/track_event.proto`

**Key Message Types:**
```protobuf
message TrackEvent {
  repeated uint64 category_iids = 3;        // Interned category IDs
  repeated string categories = 22;          // Non-interned categories
  
  oneof name_field {
    uint64 name_iid = 10;                   // Interned name
    string name = 23;                       // Non-interned name
  }
  
  enum Type {
    TYPE_UNSPECIFIED = 0;
    TYPE_SLICE_BEGIN = 1;                   // Slice start
    TYPE_SLICE_END = 2;                     // Slice end
    TYPE_INSTANT = 3;                       // Point-in-time event
    TYPE_COUNTER = 4;                       // Counter value
  }
  optional Type type = 9;
  optional uint64 track_uuid = 11;          // Track identifier
  
  oneof counter_value_field {
    int64 counter_value = 30;               // Integer counter
    double double_counter_value = 44;       // Float counter
  }
  
  repeated uint64 extra_counter_track_uuids = 31;
  repeated int64 extra_counter_values = 12;
  
  // Debug annotations for arbitrary data
  repeated DebugAnnotation debug_annotations = 4;
}

message DebugAnnotation {
  oneof value {
    bool bool_value = 1;
    int64 int_value = 2;
    double double_value = 3;
    string string_value = 4;
    bytes bytes_value = 5;
    pointer_value = 6;
  }
  string name = 10;                          // Field name
}

message TracePacket {
  optional int64 timestamp = 8;              // ns since epoch
  optional TrackEvent track_event = 11;
  optional TrackDescriptor track_descriptor = 2;
  // ... other packet types
}

message TrackDescriptor {
  uint64 uuid = 1;                           // Track UUID (must match TrackEvent.track_uuid)
  string name = 2;                           // Human-readable name
  optional ThreadDescriptor thread = 4;      // If track is a thread
  optional ProcessDescriptor process = 5;    // If track is a process
  optional CounterDescriptor counter = 7;    // If track is a counter
}

message ThreadDescriptor {
  int32 pid = 1;
  int32 tid = 2;
  string thread_name = 3;
}

message ProcessDescriptor {
  int32 pid = 1;
  string process_name = 2;
}

message CounterDescriptor {
  string unit = 1;                           // e.g., "bytes", "instructions"
  int64 multiplier = 2;                      // Scale factor for display
}
```

### 2.4 Example: Minimal Perfetto Trace Producer

**Location:** `perfetto/examples/sdk/example.cc` (simplified)

```cpp
void InitializePerfetto() {
  perfetto::TracingInitArgs args;
  args.backends = perfetto::kInProcessBackend;  // Or kSystemBackend
  perfetto::Tracing::Initialize(args);
  perfetto::TrackEvent::Register();
}

auto tracing_session = perfetto::Tracing::NewTrace();
perfetto::TraceConfig cfg;
cfg.add_buffers()->set_size_kb(1024);
auto* ds_cfg = cfg.add_data_sources()->mutable_config();
ds_cfg->set_name("track_event");
tracing_session->Setup(cfg);
tracing_session->StartBlocking();

// Generate events...
TRACE_EVENT("category", "EventName");
TRACE_EVENT("category", "BeginEvent", "arg1", value1);

tracing_session->StopBlocking();
std::vector<char> trace_data = tracing_session->ReadTraceBlocking();

// Write to file or send over IPC
```

### 2.5 Custom DataSource (Advanced)

For more control than TRACE_EVENT macros:

```cpp
class CustomDataSource : public perfetto::DataSource<CustomDataSource> {
 public:
  void OnStart(const StartArgs& args) override {
    auto packet = context->NewTracePacket();
    packet->set_timestamp(GetCurrentTimeNanos());
    auto* event = packet->set_track_event();
    event->set_type(perfetto::protos::pbzero::TrackEvent::TYPE_INSTANT);
    event->add_categories("custom");
    event->set_name("CustomEvent");
  }
};

PERFETTO_DECLARE_DATA_SOURCE(CustomDataSource);
```

---

## 3. Integration Architecture

### 3.1 Data Flow

```
Fast Models Simulation
    ↓
MTI::EventRecord (Instruction/Memory/Timing events)
    ↓
FastModelsPerfettoPlugin (Callback Handler)
    ├─ Extract timestamp from event
    ├─ Map Fast Models events to Perfetto events
    ├─ Build TracePacket protobufs
    └─ Write to Perfetto TraceWriter
    ↓
Perfetto In-Process Buffer
    ↓
.pftrace File (Protocol Buffer format)
    ↓
Perfetto UI / Analysis Tools
```

### 3.2 Timestamp Mapping

**Key Challenge:** Fast Models and Perfetto use different timestamp bases.

**Solution:**
- Fast Models: Cycle counter or nanoseconds (check SystemTraceInterface API)
- Perfetto: Nanoseconds since epoch (int64_t)
- **Mapping Strategy:**
  - Use FastModels start time as offset
  - Accumulate cycle deltas or use FastModels native nanoseconds
  - Example: `perfetto_ns = (fm_event_ns - fm_start_ns) + trace_start_ns`

### 3.3 Track UUID Assignment

**Problem:** Both systems use different identifier schemes.

**Solution:**
```cpp
// Per-core track UUIDs
map<int, uint64_t> core_track_uuids;
for (int core = 0; core < num_cores; ++core) {
    core_track_uuids[core] = GenerateTrackUUID(core);
}

// In callback:
uint64_t track_uuid = core_track_uuids[event_core_id];
packet->set_track_uuid(track_uuid);

// Emit TrackDescriptor on startup
auto desc_packet = writer->NewTracePacket();
desc_packet->set_timestamp(start_time_ns);
auto* track_desc = desc_packet->mutable_track_descriptor();
track_desc->set_uuid(core_track_uuids[0]);
track_desc->set_name("Core 0");
track_desc->mutable_process()->set_process_name("FastModels");
```

### 3.4 Event Type Mapping

| Fast Models Event | Perfetto Type | Notes |
|---|---|---|
| Instruction execution | TYPE_INSTANT | Point events for each instruction |
| Branch/Call | TYPE_SLICE_BEGIN/END | Wrap call to next return |
| Interrupt | TYPE_SLICE_BEGIN/END | Wrap interrupt handler |
| Memory access | TYPE_INSTANT + debug_annotation | Access address/size |
| Counter (IPC, cache hits) | TYPE_COUNTER | Periodic or sampled |

### 3.5 Category and Name Interning

Perfetto optimizes string deduplication:

```cpp
// Option 1: Use non-interned strings (simpler, larger trace)
auto* event = packet->set_track_event();
event->add_categories("arm.fastmodels");
event->set_name("InstructionExecuted");

// Option 2: Use interning (more complex, compact trace)
// Requires InternedData messages - use if trace is very large
```

---

## 4. Implementation Roadmap

### Phase 1: Minimal Plugin (Proof of Concept)

**Goal:** Emit PC traces to Perfetto format

**Files to Create:**
```
FastModelsPerfettoPlugin/
├── CMakeLists.txt
├── src/
│   ├── FastModelsPerfettoPlugin.h
│   ├── FastModelsPerfettoPlugin.cpp
│   ├── PerfettoTraceWriter.h
│   └── PerfettoTraceWriter.cpp
└── include/
    └── perfetto/sdk/perfetto.h (copy from perfetto/sdk/)
```

**Minimal Implementation:**
1. Extend SimpleTrace.cpp pattern
2. Initialize Perfetto in `RegisterSimulation()`
3. Convert MTI::EventRecord to TracePacket in callback
4. Use `tracing_session->ReadTraceBlocking()` on model exit
5. Write to `.pftrace` file

**Expected Output:** Basic timeline showing PC values over time

### Phase 2: Enhanced Events

**Add Support For:**
- Multiple trace sources (INST, CallTrace, GenericCounter)
- Register value annotations
- Memory access patterns
- Interrupt events

### Phase 3: Performance Optimization

- Implement interning for large traces
- Batch packet writing
- Ring buffer management

---

## 5. Code Patterns from Codebase

### 5.1 Plugin Factory Pattern (from SimpleTrace.h)

```cpp
class SimpleTrace : public MTI::PluginInstance {
 public:
  virtual eslapi::CAInterface* ObtainInterface(
      eslapi::if_name_t ifName,
      eslapi::if_rev_t minRev,
      eslapi::if_rev_t* actualRev);
  
  eslapi::CADIReturn_t RegisterSimulation(eslapi::CAInterface* simulation);
  
 private:
  eslapi::CAInterfaceRegistry interfaceRegistry;  // Helper for ObtainInterface
  MTI::EventClass* event_class;
  MTI::ValueIndex inst_pc_index;
  
  static void TracePC_Thunk(void* user_data,
                            const MTI::EventClass* event_class,
                            const struct MTI::EventRecord* record);
  void TracePC(const MTI::EventClass* event_class,
               const struct MTI::EventRecord* record);
};

extern "C" {
  PLUGIN_INTERFACE_WEXP eslapi::CAInterface* GetCAInterface() {
    return gThePluginFactory.ObtainInterface(
        MTI::PluginFactory::GetInterfaceIdentifier(), 1, nullptr);
  }
}
```

### 5.2 Event Registration Pattern (from SimpleTrace.cpp)

```cpp
eslapi::CADIReturn_t SimpleTrace::RegisterSimulation(
    eslapi::CAInterface* ca_interface) {
  MTI::SystemTraceInterface* sti = 
      ca_interface->ObtainPointer<MTI::SystemTraceInterface>();
  
  for (MTI::SystemTraceInterface::TraceComponentIndex tci = 0;
       tci < sti->GetNumOfTraceComponents(); ++tci) {
    
    eslapi::CAInterface* caif = sti->GetComponentTrace(tci);
    MTI::ComponentTraceInterface* cti = 
        caif->ObtainPointer<MTI::ComponentTraceInterface>();
    
    MTI::TraceSource* source = cti->GetTraceSource("INST");
    if (source) {
      const MTI::EventFieldType* pc_field = source->GetField("PC");
      MTI::FieldMask mask = 1 << pc_field->GetIndex();
      
      event_class = source->CreateEventClass(mask);
      inst_pc_index = event_class->GetValueIndex("PC");
      
      MTI::Status status = event_class->RegisterCallback(
          TracePC_Thunk, this);
    }
  }
  return eslapi::CADI_STATUS_OK;
}
```

### 5.3 Callback Thunk Pattern (from SimpleTrace.cpp)

```cpp
// C++ method called from callback
void SimpleTrace::TracePC(const MTI::EventClass* event_class,
                          const struct MTI::EventRecord* record) {
  uint32_t pc = record->Get<uint32_t>(event_class, inst_pc_index);
  printf("PC: 0x%08x\n", pc);
}

// C function wrapper (required for C callback interface)
void SimpleTrace::TracePC_Thunk(void* user_data,
                                const MTI::EventClass* event_class,
                                const struct MTI::EventRecord* record) {
  SimpleTrace* simple_trace = reinterpret_cast<SimpleTrace*>(user_data);
  simple_trace->TracePC(event_class, record);
}
```

---

## 6. Key Technical Challenges

### 6.1 Timestamp Synchronization
- **Issue:** MTI events may not include absolute timestamps
- **Solution:** Track FastModels cycle count and convert to nanoseconds
- **Reference:** Check SystemTraceInterface for timestamp field availability

### 6.2 Real-Time vs. Post-Trace Collection
- **Issue:** MTI callbacks are synchronous during simulation
- **Solution:** Buffer events to avoid blocking simulation, flush on stop
- **Code Pattern:** Use ring buffer with atomic write pointers

### 6.3 Memory/Performance Trade-offs
- **Large traces:** Use interning + compression
- **Real-time streaming:** Use IPC backend instead of in-process
- **Reference:** Perfetto IPC mode in AGENTS.md

### 6.4 Cross-Platform Compilation
- **Files to Check:**
  - `ARM/FastModelsPortfolio_11.30/examples/MTI/common/`
  - `perfetto/sdk/` - amalgamated header for portability
- **Note:** Perfetto SDK is header-only; embed perfetto.h directly

---

## 7. Validation Strategy

### 7.1 Test Scenarios
1. **Simple Trace Collection**
   - Load plugin with basic ARM model
   - Verify .pftrace file generated
   - Open in Perfetto UI

2. **Multi-Core Traces**
   - Use SMP model
   - Verify per-core track assignment

3. **Event Accuracy**
   - Compare MTI event counts with Perfetto packet counts
   - Validate timestamp ordering

### 7.2 Validation Tools
- `perfetto/tools/traceconv text trace.pftrace` - Convert to readable format
- `ui.perfetto.dev` - Load .pftrace for visualization
- `trace_processor_shell` - Query traces with SQL

---

## 8. References and Key Files

### Fast Models
- Core MTI: `ARM/FastModelsPortfolio_11.30/include/fmruntime/MTI/`
- Example: `ARM/FastModelsPortfolio_11.30/examples/MTI/SimpleTrace/`
- CDE Plugin Pattern: `ARM/FastModelsPortfolio_11.30/plugins/source/CDETester/`

### Perfetto
- SDK: `perfetto/sdk/perfetto.h` (amalgamated)
- Examples: `perfetto/examples/sdk/`
- Proto Definitions: `perfetto/protos/perfetto/trace/`
- Documentation: `perfetto/docs/`
- Build Guidelines: `perfetto/AGENTS.md`

### Build Systems
- Fast Models: CMake (see examples/MTI/*/CMakeLists.txt)
- Perfetto: GN + Ninja (see perfetto/AGENTS.md)

---

## 9. Integration Checklist

- [ ] Understand MTI callback flow (Section 1.3)
- [ ] Review SimpleTrace.cpp pattern (Section 5.2)
- [ ] Understand Perfetto TracePacket structure (Section 2.3)
- [ ] Choose timestamp mapping strategy (Section 3.2)
- [ ] Plan track UUID assignment (Section 3.3)
- [ ] Set up build environment for both projects
- [ ] Implement Phase 1 (minimal PC trace)
- [ ] Test with Perfetto UI
- [ ] Add multi-source support (Phase 2)
- [ ] Optimize for performance (Phase 3)

