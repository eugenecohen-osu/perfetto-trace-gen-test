#include "trace_generator.h"

#include "perfetto.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iostream>
#include <set>
#include <mutex>


// Define trace categories before using PERFETTO_TRACK_EVENT_STATIC_STORAGE
PERFETTO_DEFINE_CATEGORIES(
  perfetto::Category("arm.fastmodels"),
  perfetto::Category("arm.fastmodels.inst"),
  perfetto::Category("arm.fastmodels.mem"),
  perfetto::Category("arm.fastmodels.interrupt"),
  perfetto::Category("arm.fastmodels.counter")
);

PERFETTO_TRACK_EVENT_STATIC_STORAGE();

// Initialize static Perfetto once
namespace {
std::once_flag perfetto_init_flag;

void InitPerfettoOnce() {
  std::call_once(perfetto_init_flag, [] {
    perfetto::TracingInitArgs args;
    args.backends = perfetto::kInProcessBackend;
    perfetto::Tracing::Initialize(args);
    perfetto::TrackEvent::Register();  // Register track events
  });
}
}  // namespace

TraceGenerator::TraceGenerator(const TimebaseConfig& config)
    : timebase_(config) {
  if (!timebase_.IsValid()) {
    std::cerr << "Warning: Invalid timebase configuration\n";
  }
  InitPerfettoOnce();
}

TraceGenerator::~TraceGenerator() = default;

void TraceGenerator::AddInstruction(uint64_t cycle, uint64_t pc,
                                    uint32_t core_id,
                                    const std::string& mnemonic) {
  inst_events_.push_back({cycle, pc, core_id, mnemonic});
}

void TraceGenerator::AddMemoryAccess(uint64_t cycle, uint64_t address,
                                     uint32_t size, bool is_read,
                                     uint32_t core_id) {
  mem_events_.push_back({cycle, address, size, is_read, core_id});
}

void TraceGenerator::AddInterrupt(uint64_t cycle_begin, uint64_t cycle_end,
                                  uint32_t irq_number,
                                  const std::string& handler_name) {
  int_events_.push_back({cycle_begin, cycle_end, irq_number, handler_name});
}

void TraceGenerator::AddCounter(uint64_t cycle, uint64_t value,
                                const std::string& counter_name) {
  ctr_events_.push_back({cycle, value, counter_name});
}

size_t TraceGenerator::GetEventCount() const {
  return inst_events_.size() + mem_events_.size() + int_events_.size() +
         ctr_events_.size();
}

std::map<std::string, size_t> TraceGenerator::GetEventCountByType() const {
  return {
      {"INST", inst_events_.size()},
      {"MEM", mem_events_.size()},
      {"INT", int_events_.size()},
      {"CTR", ctr_events_.size()},
  };
}

uint64_t TraceGenerator::AllocateTrackUUID(uint32_t core_id) {
  auto it = core_track_uuids_.find(core_id);
  if (it != core_track_uuids_.end()) {
    return it->second;
  }

  // Generate deterministic UUID from core_id
  // Use a simple hash: base + core_id
  uint64_t uuid = 0x1000 + core_id;
  core_track_uuids_[core_id] = uuid;
  return uuid;
}

void TraceGenerator::InitializePerfetto() {
  // Perfetto already initialized via InitPerfettoOnce()
  perfetto::TraceConfig cfg;
  cfg.add_buffers()->set_size_kb(16384);  // 16MB trace buffer

  auto* ds_cfg = cfg.add_data_sources()->mutable_config();
  ds_cfg->set_name("track_event");
  
  // Enable all ARM FastModels categories
  perfetto::protos::gen::TrackEventConfig te_cfg;
  te_cfg.add_enabled_categories("arm.fastmodels");
  te_cfg.add_enabled_categories("arm.fastmodels.inst");
  te_cfg.add_enabled_categories("arm.fastmodels.mem");
  te_cfg.add_enabled_categories("arm.fastmodels.interrupt");
  te_cfg.add_enabled_categories("arm.fastmodels.counter");
  ds_cfg->set_track_event_config_raw(te_cfg.SerializeAsString());

  tracing_session_ = perfetto::Tracing::NewTrace();
  tracing_session_->Setup(cfg);
  tracing_session_->StartBlocking();
}

void TraceGenerator::CreateTrackDescriptors() {
  // Collect all unique core IDs
  std::set<uint32_t> core_ids;
  
  for (const auto& evt : inst_events_) {
    core_ids.insert(evt.core_id);
  }
  for (const auto& evt : mem_events_) {
    core_ids.insert(evt.core_id);
  }
  for (const auto& evt : int_events_) {
    core_ids.insert(evt.core_id);
  }
  
  // Use SetTrackDescriptor API to properly name each track for the UI
  
  // Register instruction tracks (one per core) with descriptive names
  for (uint32_t core_id : core_ids) {
    uint64_t inst_track_uuid = 0x1000 + core_id;
    perfetto::Track inst_track(inst_track_uuid);
    auto desc = inst_track.Serialize();
    
    // Build track name - must create string and then convert
    char name_buf[64];
    snprintf(name_buf, sizeof(name_buf), "Core %u - Instructions", core_id);
    desc.set_name(name_buf);
    
    perfetto::TrackEvent::SetTrackDescriptor(inst_track, desc);
  }
  
  // Register memory tracks (one per core) with descriptive names
  for (uint32_t core_id : core_ids) {
    uint64_t mem_track_uuid = 0x1100 + core_id;
    perfetto::Track mem_track(mem_track_uuid);
    auto desc = mem_track.Serialize();
    
    char name_buf[64];
    snprintf(name_buf, sizeof(name_buf), "Core %u - Memory", core_id);
    desc.set_name(name_buf);
    
    perfetto::TrackEvent::SetTrackDescriptor(mem_track, desc);
  }
  
  // Register interrupt track with descriptive name
  perfetto::Track int_track(0x2000);
  auto int_desc = int_track.Serialize();
  int_desc.set_name("All Cores - Interrupts");
  perfetto::TrackEvent::SetTrackDescriptor(int_track, int_desc);
}

void TraceGenerator::EmitEvents() {
  // Build unified event list with simulation timestamps (nanoseconds)
  struct TimedEvent {
    uint64_t ns;           // Simulation time in nanoseconds
    int type;              // 0=INST, 1=MEM, 2=INT_BEGIN, 3=INT_END, 4=CTR
    size_t index;
  };

  std::vector<TimedEvent> events;

  // Add all instruction events
  for (size_t i = 0; i < inst_events_.size(); ++i) {
    events.push_back({timebase_.CycleToNs(inst_events_[i].cycle), 0, i});
  }

  // Add all memory events
  for (size_t i = 0; i < mem_events_.size(); ++i) {
    events.push_back({timebase_.CycleToNs(mem_events_[i].cycle), 1, i});
  }

  // Add interrupt events (as BEGIN/END pairs)
  for (size_t i = 0; i < int_events_.size(); ++i) {
    events.push_back({timebase_.CycleToNs(int_events_[i].cycle_begin), 2, i});
    events.push_back({timebase_.CycleToNs(int_events_[i].cycle_end), 3, i});
  }

  // Add counter events
  for (size_t i = 0; i < ctr_events_.size(); ++i) {
    events.push_back({timebase_.CycleToNs(ctr_events_[i].cycle), 4, i});
  }

  // Sort by timestamp (stable sort preserves event order within same timestamp)
  std::stable_sort(events.begin(), events.end(),
                   [](const TimedEvent& a, const TimedEvent& b) {
                     return a.ns < b.ns;
                   });

  // Emit events with explicit simulation timestamps (nanoseconds)
  // All timestamps are from simulation cycles, NOT host wall-clock time
  
  for (const auto& event : events) {
    if (event.type == 0) {  // INST - zero-duration instant event
      const auto& evt = inst_events_[event.index];
      uint64_t inst_track_uuid = 0x1000 + evt.core_id;
      
      // Use INSTANT for zero-duration instruction events (not scoped TRACE_EVENT)
      TRACE_EVENT_INSTANT("arm.fastmodels.inst", "Instruction",
                          perfetto::Track(inst_track_uuid),
                          event.ns,  // Simulation time (nanoseconds)
                          "pc", static_cast<int64_t>(evt.pc));

    } else if (event.type == 1) {  // MEM - zero-duration instant event
      const auto& evt = mem_events_[event.index];
      uint64_t mem_track_uuid = 0x1100 + evt.core_id;
      
      // Use INSTANT for zero-duration memory access events
      TRACE_EVENT_INSTANT("arm.fastmodels.mem", "MemAccess",
                          perfetto::Track(mem_track_uuid),
                          event.ns,  // Simulation time (nanoseconds)
                          "address", static_cast<int64_t>(evt.address),
                          "size", static_cast<int64_t>(evt.size));

    } else if (event.type == 2) {  // INT_BEGIN - slice start
      const auto& evt = int_events_[event.index];
      uint64_t int_track_uuid = 0x2000;
      
      TRACE_EVENT_BEGIN("arm.fastmodels.interrupt", "IRQ Handler",
                        perfetto::Track(int_track_uuid),
                        event.ns,  // Simulation time (nanoseconds)
                        "irq", static_cast<int64_t>(evt.irq_number));

    } else if (event.type == 3) {  // INT_END - slice end
      uint64_t int_track_uuid = 0x2000;
      TRACE_EVENT_END("arm.fastmodels.interrupt",
                      perfetto::Track(int_track_uuid),
                      event.ns);  // Simulation time (nanoseconds)

    } else if (event.type == 4) {  // CTR - zero-duration counter event
      const auto& evt = ctr_events_[event.index];
      
      // Emit counter as instant event with simulation time
      TRACE_EVENT_INSTANT("arm.fastmodels.counter", "Counter",
                          perfetto::CounterTrack("System Counter"),
                          event.ns,  // Simulation time (nanoseconds)
                          "value", static_cast<int64_t>(evt.value));
    }
  }
}

void TraceGenerator::Finalize(const std::string& output_path) {
  if (!tracing_session_) {
    InitializePerfetto();
  }

  CreateTrackDescriptors();
  EmitEvents();

  // Stop tracing
  perfetto::TrackEvent::Flush();
  tracing_session_->StopBlocking();

  // Read trace data
  std::vector<char> trace_data = tracing_session_->ReadTraceBlocking();

  // Write to file
  std::ofstream output(output_path, std::ios::out | std::ios::binary);
  if (!output.is_open()) {
    std::cerr << "Error: Could not open " << output_path << " for writing\n";
    return;
  }

  output.write(&trace_data[0], std::streamsize(trace_data.size()));
  output.close();

  printf("Trace written to %s (%zu bytes)\n", output_path.c_str(),
         trace_data.size());

  auto counts = GetEventCountByType();
  printf("Events generated: INST=%zu, MEM=%zu, INT=%zu, CTR=%zu\n",
         counts["INST"], counts["MEM"], counts["INT"], counts["CTR"]);
}

