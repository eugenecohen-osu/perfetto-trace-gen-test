# Copilot Instructions for ARM Fast Models + Perfetto Integration

## Project Overview

This workspace contains two major subsystems:
1. **ARM Fast Models 11.30**: CPU/SoC simulation framework with Model Trace Interface (MTI)
2. **Perfetto**: Google's system profiling and trace visualization platform

**Primary Goal**: Create a Fast Models plugin that converts MTI trace events into Perfetto protocol buffer format for visualization in the Perfetto UI.

---

## Critical Architecture Patterns

### 1. MTI Plugin System (ARM Side)

**Key Pattern**: Callback-based event streaming via dynamic plugins

```cpp
// ALL MTI plugins follow this structure:
extern "C" {
  PLUGIN_INTERFACE_WEXP eslapi::CAInterface *GetCAInterface();  // Entry point
}

// Registration via interface registry
PluginFactory → PluginInstance → RegisterSimulation(SystemTraceInterface)
    → ComponentTraceInterface → TraceSource → EventClass → RegisterCallback()

// Callbacks are synchronous and occur during simulation
void OnEventCallback(void* user_data, const MTI::EventClass* ec, 
                    const MTI::EventRecord* record) {
  uint64_t value = record->Get<uint64_t>(ec, value_index);
  // MUST be fast - blocks simulation
}
```

**Critical Details**:
- Plugin loaded dynamically: `--plugin libMyPlugin.so` or `FM_PLUGINS` env var
- Callbacks are **synchronous** - simulation stalls until callback returns
- Must extract field values using `Get<T>(eventClass, valueIndex)` pattern
- Field masks determine which events fire: `mask = 1 << field_index`

**Reference**: `ARM/FastModelsPortfolio_11.30/examples/MTI/SimpleTrace/`

### 2. Perfetto Trace Format (Perfetto Side)

**Key Pattern**: Protocol Buffer-based event serialization with track semantics

```protobuf
// All traces are collections of:
TracePacket {
  timestamp: int64_ns;           // Nanoseconds since epoch
  track_event: {
    type: TYPE_SLICE_BEGIN|TYPE_SLICE_END|TYPE_INSTANT|TYPE_COUNTER;
    track_uuid: uint64;          // Identifies which track (thread/core/etc)
    categories: ["arm.fastmodels"];
    name: "EventName";
    counter_value: int64;        // For TYPE_COUNTER
  }
}

// Tracks must be declared:
TracePacket {
  track_descriptor: {
    uuid: uint64;
    name: "Core 0";
    thread_descriptor { pid: 0, tid: 0 } | process_descriptor { pid: 0 }
  }
}
```

**Critical Details**:
- All timestamps **must** be in nanoseconds (int64_t)
- Track UUIDs must be globally unique and consistent across packets
- Type constraints: `TYPE_COUNTER` requires no name/categories
- Slices must nest properly (BEGIN/END pairs)

**Reference**: `perfetto/include/perfetto/tracing/track_event.h`, `perfetto/examples/sdk/example.cc`

### 3. Integration Point: Event Conversion

**Mapping Fast Models → Perfetto**:

| Fast Models | Perfetto | Code Pattern |
|---|---|---|
| MTI::EventRecord with timestamp | TracePacket with int64_ns | `perfetto_ns = (fm_cycles * ns_per_cycle) + start_offset` |
| Component/Core ID | track_uuid | `static map<int, uint64_t> core_uuids` |
| PC/Instruction fields | debug_annotations or name | `event->add_debug_annotation()->set_name("pc"); set_int_value(0x...)` |
| Multiple trace sources | Multiple EventClass + callbacks | Register separate EventClass per source |

---

## Developer Workflow

### Adding Features

**Pattern for new trace source**:
1. Open `examples/MTI/SimpleTrace/` - **this is the template**
2. Call `cti->GetTraceSource("SOURCE_NAME")`
3. Get field: `const MTI::EventFieldType* f = source->GetField("FIELD")`
4. Create mask: `MTI::FieldMask m = 1 << f->GetIndex()`
5. Create event class: `source->CreateEventClass(mask)`
6. Register callback with thunk pattern (see code example)

**Pattern for Perfetto event emission**:
- Use `TRACE_EVENT("category", "name")` macro (simple path)
- Or manual: `auto pkt = writer->NewTracePacket(); pkt->set_track_event()->set_...()`

### Building

**Fast Models plugins** use CMake (standard C++ project):
```bash
mkdir build && cd build
cmake .. -DFM_INSTALL_DIR=/path/to/FastModels
cmake --build .
```

**Perfetto** uses GN + Ninja (custom build system). Commands in `perfetto/AGENTS.md`:
```bash
tools/gn gen --check out/default
tools/ninja -C out/default target_name
```

### Testing Strategy

1. **Unit test on mock data**: Create synthetic MTI::EventRecord
2. **Integration test with small model**: Use dhrystone or brot examples
3. **Validation**: Compare event count before/after: `event_class->GetValueIndex()` 
4. **Visual validation**: Load `.pftrace` in https://ui.perfetto.dev

---

## Project-Specific Conventions

### Naming
- MTI plugins: `CamelCase.h/cpp` (see SimpleTrace.h)
- Perfetto types: Use `perfetto::` namespace
- Track UUIDs: `uint64_t` derived from `std::hash<int>` of core ID

### Timestamp Handling
- **Rule**: Always convert to nanoseconds before emitting to Perfetto
- **Store**: Fast Models cycle start time + cycle offset + nanos_per_cycle multiplier
- **Validate**: Timestamps must be monotonically increasing per track

### Memory Management
- **Callbacks must not allocate** (in hot path)
- Use pre-allocated ring buffers for event buffering
- Clean up in `Release()` method

### Thread Safety
- MTI callbacks are **single-threaded** (from simulation thread)
- Perfetto writer is thread-safe but expect contention
- Use atomic operations for stop flags

---

## Common Pitfalls & Solutions

| Issue | Root Cause | Solution |
|---|---|---|
| Plugin not loading | Missing `GetCAInterface()` export | Add `extern "C"` and `PLUGIN_INTERFACE_WEXP` |
| Callbacks not firing | Field mask wrong or source name misspelled | Print available sources with `GetTraceSource(nullptr)` iteration |
| Empty trace file | `Release()` not called or `Flush()` missed | Add `perfetto::TrackEvent::Flush()` before stop |
| Timestamp inversion | Cycle counter wrapping or overflow | Use 64-bit counters, validate monotonicity |
| Corrupted `.pftrace` | Incomplete proto write or buffer overflow | Use `tracing_session->ReadTraceBlocking()` (safe path) |

---

## Key Files to Reference

### ARM Fast Models
- **MTI Core**: `ARM/FastModelsPortfolio_11.30/include/fmruntime/MTI/`
  - `ModelTraceInterface.h` → `SystemTraceInterface` → `ComponentTraceInterface`
  - `PluginInterface.h` → Entry point definition
  - `PluginFactory.h` → Factory pattern for plugin creation

- **Working Examples**: `ARM/FastModelsPortfolio_11.30/examples/MTI/`
  - `SimpleTrace/` - **Start here** (minimal)
  - `CallTrace/` - Multi-event, richer semantics
  - `GenericCounter/` - Counter-based tracing

### Perfetto
- **SDK**: `perfetto/sdk/perfetto.h` (amalgamated single header)
- **Tracing API**: `perfetto/include/perfetto/tracing/`
  - `track_event.h` - TRACE_EVENT macros
  - `data_source.h` - Custom producers
  - `tracing.h` - Session management

- **Protos**: `perfetto/protos/perfetto/trace/track_event/`
  - `track_event.proto` - Message definitions
  - `debug_annotation.proto` - Custom data fields

- **Examples**: `perfetto/examples/sdk/`
  - `example.cc` - In-process tracing
  - `example_custom_data_source.cc` - Custom data source

### Integration Docs
- **Comprehensive Analysis**: `FAST_MODELS_PERFETTO_INTEGRATION.md`
- **Quick Start**: `FAST_MODELS_PERFETTO_QUICK_START.md`

---

## Debugging Tips

### Verify Plugin Loads
```cpp
// In RegisterSimulation, add:
fprintf(stderr, "Plugin registered\n");
if (!sti) { fprintf(stderr, "No STI\n"); return ERROR; }
for(int i=0; i < sti->GetNumOfTraceComponents(); ++i) {
  fprintf(stderr, "Component %d found\n", i);
}
```

### Verify Callbacks Fire
```cpp
static int callback_count = 0;
void OnEvent(...) {
  callback_count++;
  if (callback_count % 10000 == 0) {
    fprintf(stderr, "Callbacks: %d\n", callback_count);
  }
}
```

### Validate Trace Output
```bash
# Convert to readable format
./perfetto/tools/traceconv text trace.pftrace | head -100

# Query with SQL
echo "SELECT COUNT(*) FROM track_event;" | \
  ./perfetto/tools/trace_processor_shell trace.pftrace
```

### Check Undefined Symbols
```bash
nm -D ./lib/libPlugin.so | grep UND  # Should be minimal
ldd ./lib/libPlugin.so              # Check dependencies
```

---

## Performance Considerations

1. **Callback latency**: Must complete in < 100 cycles to avoid simulation slowdown
2. **Memory footprint**: Trace buffers grow ~1-10 MB per second at 1 GHz
3. **Perfetto batching**: Use `TRACE_EVENT_INSTANT` not manual packet creation
4. **Interning**: For > 100MB traces, implement category/name deduplication

For large traces, see Phase 3 in `FAST_MODELS_PERFETTO_INTEGRATION.md`.

---

## When to Reference What

| Task | Primary Reference | Secondary |
|---|---|---|
| Add new trace source | SimpleTrace.cpp (Section 5.2) | MTI headers |
| Fix timestamp issues | Integration doc Section 3.2 | Perfetto timestamp semantics |
| Debug callback issues | Common Pitfalls table above | MTI_ext.h for field access |
| Build system | CMakeLists.txt in Quick Start | perfetto/AGENTS.md for GN |
| Add multi-core support | Integration doc Section 3.3 | CallTrace example |
| Optimize trace size | Integration doc Section 6.3 | Perfetto interning docs |

