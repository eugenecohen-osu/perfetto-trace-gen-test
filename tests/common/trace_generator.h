#pragma once

#include "timebase_config.h"
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

// Forward declaration
namespace perfetto {
class TracingSession;
}

// Event types matching Perfetto TrackEvent proto
enum class EventType {
  TYPE_INSTANT = 3,      // Point-in-time event
  TYPE_SLICE_BEGIN = 1,  // Slice start (e.g., interrupt handler begin)
  TYPE_SLICE_END = 2,    // Slice end
  TYPE_COUNTER = 4,      // Counter sample
};

// Instruction trace event
struct InstructionEvent {
  uint64_t cycle;
  uint64_t pc;
  uint32_t core_id = 0;
  std::string mnemonic;  // Optional: "ADD", "LOAD", etc.
};

// Memory access event
struct MemoryAccessEvent {
  uint64_t cycle;
  uint64_t address;
  uint32_t size;
  bool is_read;
  uint32_t core_id = 0;
};

// Interrupt/exception event (wrapped as slice: BEGIN at cycle_begin, END at
// cycle_end)
struct InterruptEvent {
  uint64_t cycle_begin;
  uint64_t cycle_end;
  uint32_t irq_number;
  std::string handler_name;
  uint32_t core_id = 0;
};

// Performance counter sample
struct CounterEvent {
  uint64_t cycle;
  uint64_t value;
  std::string counter_name;
};

class TraceGenerator {
 public:
  // Create generator with given timebase config
  explicit TraceGenerator(const TimebaseConfig& config);
  ~TraceGenerator();

  // Delete copy operations
  TraceGenerator(const TraceGenerator&) = delete;
  TraceGenerator& operator=(const TraceGenerator&) = delete;

  // Add events to the trace
  // Note: Events are internally sorted by time before emission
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

  // Finalize trace collection and write to file
  // Must be called once after all events added
  void Finalize(const std::string& output_path);

  // Get statistics
  size_t GetEventCount() const;
  std::map<std::string, size_t> GetEventCountByType() const;

 private:
  TimebaseConfig timebase_;
  std::string trace_category_ = "arm.fastmodels";

  // Event storage (sorted by cycle in Finalize)
  std::vector<InstructionEvent> inst_events_;
  std::vector<MemoryAccessEvent> mem_events_;
  std::vector<InterruptEvent> int_events_;
  std::vector<CounterEvent> ctr_events_;

  // Perfetto session
  std::unique_ptr<perfetto::TracingSession> tracing_session_;

  // Track management
  std::map<uint32_t, uint64_t> core_track_uuids_;  // core_id -> track UUID
  uint64_t counter_track_uuid_ = 0;

  // Internal implementation
  void InitializePerfetto();
  void CreateTrackDescriptors();
  void EmitEvents();

  // Helper to allocate unique track UUIDs
  uint64_t AllocateTrackUUID(uint32_t core_id);
};

