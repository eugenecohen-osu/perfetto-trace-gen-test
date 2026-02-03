#include "trace_generator.h"

#include "perfetto.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iostream>

// Initialize static Perfetto once
namespace {
std::once_flag perfetto_init_flag;

void InitPerfettoOnce() {
  std::call_once(perfetto_init_flag, [] {
    perfetto::TracingInitArgs args;
    args.backends = perfetto::kInProcessBackend;
    perfetto::Tracing::Initialize(args);
    perfetto::TrackEvent::Register();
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
  cfg.add_buffers()->set_size_kb(8192);  // 8MB trace buffer

  auto* ds_cfg = cfg.add_data_sources()->mutable_config();
  ds_cfg->set_name("track_event");

  tracing_session_ = perfetto::Tracing::NewTrace();
  tracing_session_->Setup(cfg);
  tracing_session_->StartBlocking();
}

void TraceGenerator::CreateTrackDescriptors() {
  // Collect all unique core IDs
  std::set<uint32_t> core_ids;
  for (const auto& evt : inst_events_) core_ids.insert(evt.core_id);
  for (const auto& evt : mem_events_) core_ids.insert(evt.core_id);

  // Create track for each core
  for (uint32_t core_id : core_ids) {
    uint64_t uuid = AllocateTrackUUID(core_id);
    perfetto::ProcessTrack process_track = perfetto::ProcessTrack::Current();
    perfetto::ThreadTrack thread_track(uuid, process_track);

    perfetto::protos::gen::TrackDescriptor descriptor;
    descriptor.set_uuid(uuid);
    descriptor.set_name(std::string("Core ") + std::to_string(core_id));
    descriptor.mutable_thread()->set_pid(0);
    descriptor.mutable_thread()->set_tid(core_id);
    descriptor.mutable_thread()->set_thread_name(std::string("Core ") +
                                                  std::to_string(core_id));

    perfetto::TrackEvent::SetTrackDescriptor(thread_track, descriptor);
  }

  // Create counter track if needed
  if (!ctr_events_.empty()) {
    counter_track_uuid_ = 0x2000;
    perfetto::CounterTrack counter_track(counter_track_uuid_);

    perfetto::protos::gen::TrackDescriptor descriptor;
    descriptor.set_uuid(counter_track_uuid_);
    descriptor.set_name("IPC (Instructions Per Cycle)");
    descriptor.mutable_counter()->set_unit("instructions");

    perfetto::TrackEvent::SetTrackDescriptor(counter_track, descriptor);
  }
}

void TraceGenerator::EmitEvents() {
  // Build unified event list with timestamps
  struct TimedEvent {
    uint64_t ns;
    int type;  // 0=INST, 1=MEM, 2=INT_BEGIN, 3=INT_END, 4=CTR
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

  // Emit events
  for (const auto& event : events) {
    if (event.type == 0) {  // INST
      const auto& evt = inst_events_[event.index];
      uint64_t uuid = AllocateTrackUUID(evt.core_id);
      perfetto::ThreadTrack track(uuid);

      TRACE_EVENT_INSTANT(trace_category_, "Instruction", track, "pc",
                          static_cast<void*>(reinterpret_cast<void*>(evt.pc)));

    } else if (event.type == 1) {  // MEM
      const auto& evt = mem_events_[event.index];
      uint64_t uuid = AllocateTrackUUID(evt.core_id);
      perfetto::ThreadTrack track(uuid);

      std::string access_type = evt.is_read ? "Load" : "Store";
      TRACE_EVENT_INSTANT(trace_category_, access_type, track, "address",
                          static_cast<void*>(reinterpret_cast<void*>(evt.address)),
                          "size", evt.size);

    } else if (event.type == 2) {  // INT_BEGIN
      const auto& evt = int_events_[event.index];
      TRACE_EVENT_BEGIN(trace_category_, evt.handler_name.c_str(), "irq",
                        evt.irq_number);

    } else if (event.type == 3) {  // INT_END
      TRACE_EVENT_END(trace_category_);

    } else if (event.type == 4) {  // CTR
      const auto& evt = ctr_events_[event.index];
      perfetto::CounterTrack counter_track(counter_track_uuid_);
      TRACE_COUNTER(trace_category_, evt.counter_name.c_str(), counter_track,
                    evt.value);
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

