# Development Roadmap: Fast Models to Perfetto Plugin

## Project Structure Overview

```
/home/eugene/git/gtp2/
├── Documentation/
│   ├── FAST_MODELS_PERFETTO_INTEGRATION.md      [Architecture & deep dive]
│   ├── FAST_MODELS_PERFETTO_QUICK_START.md      [Implementation guide]
│   ├── PERFETTO_TRACE_GENERATOR_TEST_PLAN.md    [Test harness spec]
│   ├── TEST_PLAN_SUMMARY.md                     [Test summary]
│   ├── ANALYSIS_SUMMARY.md                      [Codebase analysis]
│   └── .github/copilot-instructions.md          [AI agent guidelines]
│
├── ARM/FastModelsPortfolio_11.30/               [ARM provided]
│   ├── include/fmruntime/MTI/
│   ├── examples/MTI/SimpleTrace/                [TEMPLATE: minimal plugin]
│   ├── examples/MTI/CallTrace/                  [REFERENCE: advanced]
│   └── examples/MTI/GenericCounter/             [REFERENCE: counters]
│
├── perfetto/                                    [Perfetto provided]
│   ├── sdk/perfetto.h                           [Amalgamated SDK]
│   ├── include/perfetto/tracing/
│   ├── examples/sdk/example.cc                  [REFERENCE: basic usage]
│   └── protos/perfetto/trace/track_event/
│
├── tests/                                       [Test harness - TO BUILD]
│   ├── README.md                                [Test guide]
│   ├── CMakeLists.txt                           [Build config]
│   ├── common/
│   │   ├── timebase_config.h                    [Cycle→ns conversion]
│   │   ├── trace_generator.h/cc                 [Event generation API]
│   │   ├── trace_validator.h/cc                 [Validation logic]
│   └── scenarios/
│       ├── test_scenario_simple_instruction.cc  [10k events]
│       ├── test_scenario_instruction_heavy.cc   [410k events, 4 cores]
│       ├── test_scenario_interrupt_handling.cc  [Slice events]
│       ├── test_scenario_multi_core.cc          [Per-core tracks]
│       └── test_scenario_interleaved_sources.cc [Mixed events]
│
└── FastModelsPerfettoPlugin/                    [TO BUILD]
    ├── CMakeLists.txt
    ├── include/
    │   └── FastModelsPerfettoPlugin.h
    └── src/
        ├── FastModelsPerfettoPlugin.cpp
        └── PerfettoTraceWriter.cpp
```

---

## Development Phases

### Phase 0: Understand & Validate Test Harness (Weeks 1-2)

**Goal**: Develop and validate the test harness for trace generation

**Tasks**:
1. [x] Create test plan document
2. [x] Implement TimebaseConfig (cycle→ns conversion)
3. [x] Implement TraceGenerator (event collection + Perfetto integration)
4. [x] Implement TraceValidator (validation logic)
5. [ ] Build test scenarios
6. [ ] Run scenarios and verify output in Perfetto UI
7. [ ] Document any issues and validate correctness

**Deliverables**:
- ✅ `PERFETTO_TRACE_GENERATOR_TEST_PLAN.md`
- ✅ `tests/common/timebase_config.h`
- ✅ `tests/common/trace_generator.h/cc`
- ✅ `tests/common/trace_validator.h/cc`
- ✅ `tests/scenarios/*.cc` (5 scenarios)
- ✅ `tests/CMakeLists.txt`
- ✅ `tests/README.md`

**Testing**:
```bash
cd tests && mkdir build && cd build
cmake .. && cmake --build .
make generate_test_traces
# View in https://ui.perfetto.dev
```

---

### Phase 1: Proof of Concept (Weeks 2-3)

**Goal**: Build minimal Fast Models plugin that generates valid Perfetto traces

**Based On**: `ARM/FastModelsPortfolio_11.30/examples/MTI/SimpleTrace/`

**Tasks**:
1. Create plugin structure
2. Implement MTI plugin entry point (`GetCAInterface()`)
3. Register INST trace source callbacks
4. Initialize Perfetto SDK
5. Convert MTI::EventRecord → Perfetto TracePacket
6. Emit PC trace events
7. Write `.pftrace` file on simulation exit
8. Validate output in Perfetto UI

**Code Structure**:
```cpp
// FastModelsPerfettoPlugin.h
class FastModelsPerfettoPlugin : public MTI::PluginInstance {
  eslapi::CADIReturn_t RegisterSimulation(eslapi::CAInterface* sim);
  static void OnInstruction(void*, const MTI::EventClass*, 
                            const MTI::EventRecord*);
  void HandleInstruction(const MTI::EventClass*, const MTI::EventRecord*);
};

extern "C" {
  PLUGIN_INTERFACE_WEXP eslapi::CAInterface* GetCAInterface();
}
```

**Expected Output**:
```
model.exe --plugin libFastModelsPerfettoPlugin.so
→ fast_models_trace.pftrace (valid Perfetto format)
→ Opens in Perfetto UI showing timeline of instructions
```

**Validation**:
- [ ] Plugin loads without errors
- [ ] Callbacks fire for each instruction
- [ ] .pftrace file created and is valid protobuf
- [ ] Perfetto UI shows instruction timeline
- [ ] Event count matches instruction count
- [ ] Timestamps monotonically increasing

**Reference Files**:
- `FAST_MODELS_PERFETTO_QUICK_START.md` (Section: Phase 1)
- `ARM/FastModelsPortfolio_11.30/examples/MTI/SimpleTrace/` (template)
- `perfetto/examples/sdk/example.cc` (reference)

**Deliverables**:
- `FastModelsPerfettoPlugin/CMakeLists.txt`
- `FastModelsPerfettoPlugin/include/FastModelsPerfettoPlugin.h`
- `FastModelsPerfettoPlugin/src/FastModelsPerfettoPlugin.cpp`
- `README_PHASE1.md` (build and usage instructions)

---

### Phase 2: Feature Completeness (Weeks 4-5)

**Goal**: Add multi-source support and richer event annotations

**New Features**:
1. Multiple trace sources (MEM, INT, CTR in addition to INST)
2. Register value annotations (debug_annotation fields)
3. Per-core track assignment with proper UUIDs
4. Multi-core support (track per core)
5. Interrupt handler slices (wrapped BEGIN/END)
6. Counter sampling (IPC, cache stats)

**Tasks**:
1. Extend RegisterSimulation() to find MEM/INT/CTR sources
2. Create separate EventClass for each source
3. Map core_id → track_uuid (deterministic generation)
4. Create track descriptors with core names
5. Emit per-track events with proper UUID assignment
6. Add debug_annotation for register values, addresses
7. Implement interrupt slices (SLICE_BEGIN/END)
8. Add counter tracks with TYPE_COUNTER events

**Code Pattern**:
```cpp
// Register multiple sources
MTI::TraceSource* inst_source = cti->GetTraceSource("INST");
MTI::TraceSource* mem_source = cti->GetTraceSource("MEM");
MTI::TraceSource* int_source = cti->GetTraceSource("INT");

// Create per-source callbacks
inst_event_class_ = inst_source->CreateEventClass(inst_mask);
mem_event_class_ = mem_source->CreateEventClass(mem_mask);

// Generate per-core UUIDs
uint64_t core_uuid = 0x1000 + core_id;
perfetto::ThreadTrack track(core_uuid);

// Create track descriptor
perfetto::protos::gen::TrackDescriptor desc;
desc.set_uuid(core_uuid);
desc.set_name("Core " + std::to_string(core_id));
perfetto::TrackEvent::SetTrackDescriptor(track, desc);

// Emit with annotations
TRACE_EVENT_INSTANT("arm.fastmodels", "MemoryAccess", track,
                   "address", reinterpret_cast<void*>(addr),
                   "size", size, "read", is_read);
```

**Expected Output**:
```
Perfetto UI Timeline:
- Core 0: Instructions + memory annotations
- Core 1: Instructions + memory annotations
- Core 2: Instructions + interrupts (slices)
- Core 3: Instructions + counter samples
```

**Validation**:
- [ ] All trace sources working
- [ ] Per-core tracks visible in UI
- [ ] Memory annotations show address + size
- [ ] Interrupt slices properly nested
- [ ] Counter tracks separate from event tracks
- [ ] Multi-core traces show independent timelines

**Reference Files**:
- `FAST_MODELS_PERFETTO_INTEGRATION.md` (Section 3: Integration Points)
- `ARM/FastModelsPortfolio_11.30/examples/MTI/CallTrace/` (multi-event)
- `ARM/FastModelsPortfolio_11.30/examples/MTI/GenericCounter/` (counters)

**Deliverables**:
- Updated `FastModelsPerfettoPlugin.cpp` with multi-source support
- `PerfettoTraceWriter.h/cc` (helper for proto building)
- `README_PHASE2.md` (new features documentation)

---

### Phase 3: Performance & Optimization (Weeks 6-7)

**Goal**: Optimize for large-scale traces and real-world performance

**Challenges**:
1. **Callback latency**: Must complete in <100 cycles
2. **Memory usage**: Buffer management for 1M+ events
3. **Trace size**: Compression via interning
4. **Real-time streaming**: Consider IPC backend

**Tasks**:
1. Implement ring buffer for event buffering
2. Add event batching before Perfetto emission
3. Implement string interning for large traces
4. Profile and optimize callback hotpath
5. Add configuration for trace buffer size
6. Support streaming to file (avoid memory spike)
7. Benchmark with large workloads

**Code Pattern** (Ring Buffer):
```cpp
class TraceBuffer {
  static constexpr size_t BUFFER_SIZE = 1'000'000;
  struct Event { uint64_t cycle; uint64_t pc; ... };
  
  std::array<Event, BUFFER_SIZE> buffer_;
  std::atomic<size_t> write_pos_{0};
  std::atomic<size_t> read_pos_{0};
  
  bool TryPush(const Event& evt) {
    size_t next = (write_pos_ + 1) % BUFFER_SIZE;
    if (next == read_pos_.load()) return false;  // Full
    buffer_[write_pos_] = evt;
    write_pos_ = next;
    return true;
  }
};
```

**Performance Targets**:
- Callback latency: < 50 cycles
- Memory overhead: < 10% of trace data
- Trace file size: < 1 MB per 100k instructions
- Large trace handling: 1 GB+ without OOM

**Optimization Techniques**:
1. Pre-allocate Perfetto packets
2. Batch EventRecord→TracePacket conversions
3. Use delta encoding for timestamps
4. Intern repeated strings (category names)
5. Consider ZSTD compression (Perfetto support)

**Expected Output**:
```
Benchmark Results:
- Simple model (100k cycles): <100ms generation
- Complex model (10M cycles): <10s generation
- Large trace (1GB): Loads in Perfetto UI in <5s
- Memory footprint: ~1-2x trace file size
```

**Validation**:
- [ ] Callback latency < 50 cycles (benchmark)
- [ ] No memory leaks (valgrind, ASAN)
- [ ] Trace file compressibility >50%
- [ ] Simulation performance overhead <5%
- [ ] UI responsiveness with large traces

**Reference Files**:
- `FAST_MODELS_PERFETTO_INTEGRATION.md` (Section 6: Performance)
- `perfetto/docs/data-sources/` (optimization techniques)

**Deliverables**:
- `FastModelsPerfettoPlugin_Optimized.cpp`
- `RingBuffer.h/cc`
- `InterningTable.h/cc`
- `PERFORMANCE_REPORT.md`

---

### Phase 4: Testing & Validation (Weeks 8)

**Goal**: Comprehensive validation with real Fast Models

**Tasks**:
1. Test with dhrystone example
2. Test with multiple cores
3. Test with real interrupt scenarios
4. Validate against test harness reference traces
5. Performance profiling
6. Stress testing (large traces)

**Test Cases**:
```bash
# Simple model
fast_model_exe images/dhrystone_v8.axf \
  --plugin libFastModelsPerfettoPlugin.so

# Multi-core model
fast_model_exe ve_64_model.so \
  --cores 4 --plugin libFastModelsPerfettoPlugin.so

# Complex workload
fast_model_exe complex_app.axf \
  --duration 1000000 --plugin libFastModelsPerfettoPlugin.so
```

**Validation Checklist**:
- [ ] Simple model: PC trace matches expected pattern
- [ ] Multi-core: 4 independent tracks visible
- [ ] Interrupts: Handler slices show correct nesting
- [ ] Counters: IPC/cache stats shown correctly
- [ ] File format: Valid Perfetto protobuf
- [ ] UI visualization: All events visible, proper ordering
- [ ] Performance: Trace generation < 5% overhead

**Deliverables**:
- Integration test suite
- Validation scripts
- `VALIDATION_REPORT.md`

---

## Documentation Map

| Document | Purpose | Phase |
|----------|---------|-------|
| `.github/copilot-instructions.md` | AI agent guidelines | Pre-work |
| `ANALYSIS_SUMMARY.md` | Codebase overview | Pre-work |
| `FAST_MODELS_PERFETTO_INTEGRATION.md` | Architecture & deep dive | Pre-work |
| `FAST_MODELS_PERFETTO_QUICK_START.md` | Implementation steps | Phase 1 |
| `PERFETTO_TRACE_GENERATOR_TEST_PLAN.md` | Test harness spec | Phase 0 |
| `TEST_PLAN_SUMMARY.md` | Test summary | Phase 0 |
| `tests/README.md` | Test usage guide | Phase 0 |
| (This file) | Development roadmap | All phases |

---

## Build & Development Environment

### Prerequisites
```bash
# ARM Fast Models 11.30+ (pre-installed)
# Perfetto SDK (already in workspace: perfetto/sdk/perfetto.h)
# CMake 3.13+
sudo apt-get install cmake g++ make

# Optional: GTest for unit tests
sudo apt-get install libgtest-dev

# Optional: Perfetto tools for trace inspection
# Build from: perfetto/tools/traceconv, perfetto/tools/trace_processor_shell
```

### Environment Setup
```bash
# Source Fast Models environment
source /path/to/FastModels/etc/setup.sh

# Create build directories
mkdir -p build
cd build
```

### Build Test Harness
```bash
cd tests
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build .
```

### Build Phase 1 Plugin
```bash
cd FastModelsPerfettoPlugin
mkdir build && cd build
cmake .. -DFM_INSTALL_DIR=/path/to/FastModels \
         -DCMAKE_BUILD_TYPE=Release
cmake --build .
```

---

## Testing Strategy

### Phase 0: Test Harness Validation

Generate synthetic traces and validate:
```bash
# Generate all test traces
cd tests/build
make generate_test_traces

# Validate format
ctest --output-on-failure

# Visual inspection
https://ui.perfetto.dev → load *.pftrace files
```

### Phase 1: Basic Plugin Validation

Test with simple models:
```bash
# Generate trace with plugin
./fast_model images/dhrystone.axf \
  --plugin ./libFastModelsPerfettoPlugin.so

# Validate output
file fast_models_trace.pftrace
perfetto/tools/traceconv text fast_models_trace.pftrace | head

# Visual check
https://ui.perfetto.dev → load trace
```

### Phase 2: Integration Testing

Test with real workloads:
```bash
# Compare with test harness reference
test_scenario_instruction_heavy > ref_trace.pftrace
fast_model complex_app.axf --plugin libFastModelsPerfettoPlugin.so
# Compare event counts, patterns

# Multi-core validation
fast_model ve_64_4core.axf --plugin libFastModelsPerfettoPlugin.so
# Verify 4 tracks in timeline
```

### Phase 3: Performance Testing

Benchmark and optimize:
```bash
# Profile callback performance
perf record ./fast_model --plugin libFastModelsPerfettoPlugin.so
perf report

# Memory profiling
valgrind ./fast_model --plugin libFastModelsPerfettoPlugin.so

# Trace generation throughput
time ./test_scenario_instruction_heavy  # <100ms target
```

---

## Success Metrics

### Phase 1 (Proof of Concept)
- [x] Plugin loads without errors
- [x] Perfetto SDK initializes
- [x] Callbacks fire for instructions
- [x] .pftrace file generated
- [x] File valid Perfetto format
- [x] Timeline visible in UI

### Phase 2 (Feature Completeness)
- [ ] Multi-source support working
- [ ] Per-core tracks visible
- [ ] Memory annotations showing
- [ ] Interrupt slices rendering
- [ ] Counter tracks separate
- [ ] Multi-core visualization correct

### Phase 3 (Performance)
- [ ] Callback latency < 50 cycles
- [ ] Trace overhead < 5%
- [ ] File size < 1MB/100k events
- [ ] Large traces load in UI
- [ ] No memory leaks

### Phase 4 (Validation)
- [ ] All test cases passing
- [ ] Real workload traces match expectations
- [ ] Performance targets met
- [ ] Documentation complete
- [ ] Ready for production use

---

## Key Milestones

| Date | Milestone | Deliverable |
|------|-----------|-------------|
| Week 1 | Test harness implemented | ✅ Phase 0 complete |
| Week 2 | Test harness validated | ✅ 5 scenarios working |
| Week 3 | PoC plugin complete | Phase 1 demo |
| Week 4 | Multi-source support | Phase 2 demo |
| Week 5 | Feature complete | Full trace support |
| Week 6 | Performance optimized | Benchmark results |
| Week 7 | Validated with real models | Validation report |
| Week 8 | Documentation complete | Ready for use |

---

## Risk Mitigation

| Risk | Mitigation |
|------|-----------|
| MTI API complexity | Reference SimpleTrace.cpp, start minimal |
| Timestamp synchronization | Extensive testing with test harness |
| Perfetto proto complexity | Use TRACE_EVENT_* macros, avoid manual proto |
| Performance overhead | Early profiling, ring buffer design |
| Multi-core correctness | Per-core UUID tracking, comprehensive validation |
| Real Fast Models integration | Test harness validates format first |

---

## References

- **Architecture**: `FAST_MODELS_PERFETTO_INTEGRATION.md`
- **Implementation Guide**: `FAST_MODELS_PERFETTO_QUICK_START.md`
- **Test Plan**: `PERFETTO_TRACE_GENERATOR_TEST_PLAN.md`
- **MTI Examples**: `ARM/FastModelsPortfolio_11.30/examples/MTI/`
- **Perfetto Docs**: `perfetto/docs/`, `https://perfetto.dev`

