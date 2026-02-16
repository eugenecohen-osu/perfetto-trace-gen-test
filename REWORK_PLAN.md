# Rework Plan: Lossless High-Water-Mark Buffer Management

## Goal

Replace the current triple-buffered architecture with Perfetto's built-in `write_into_file` streaming mode to achieve lossless, blocking, high-water-mark buffer management that produces valid `.pftrace` files viewable in the Perfetto UI with distinct tracks per trace source.

## Problems Being Fixed

1. **Triple buffering** — `event_buffer_` (unbounded vector), Perfetto internal buffer (16MB), and `PerfettoTraceBuffer` (10MB custom byte buffer) are redundant and fight each other.
2. **`ReadTraceBlocking()` mid-session** — This is a destructive read that consumes track descriptors, making subsequent segments unviewable.
3. **Raw byte concatenation** — Appending raw bytes from multiple `ReadTraceBlocking()` calls via `std::ios::app` produces an invalid protobuf trace file.
4. **Wrong buffer monitored** — `PerfettoTraceBuffer::IsHighWaterMarkReached()` checks the custom byte buffer, not Perfetto's internal buffer. Perfetto's buffer can silently overflow.
5. **Unnecessary sorting** — MTI callbacks fire in simulation order (single-threaded per core). Cross-core sorting is unnecessary since Perfetto tracks are independent timelines.
6. **Duplicate category macros** — `PERFETTO_DEFINE_CATEGORIES` and `PERFETTO_TRACK_EVENT_STATIC_STORAGE()` appear in both `MTIPerfettoPlugin.cpp` and `tests/common/trace_generator.cc`. These are process-global and cannot appear twice in one binary.

## New Architecture

```
MTI Callback (hot path, single-threaded)
    │
    ├─ First time seeing this core_id? → SetTrackDescriptor() (lazy registration)
    │
    ├─ TRACE_EVENT_INSTANT("arm.fastmodels.inst", ..., perfetto::Track(uuid), ns, ...)
    │     └─ Lock-free thread-local write into Perfetto's internal buffer (~100ns)
    │
    └─ if (++event_count_ % flush_event_interval_ == 0)
          └─ tracing_session_->FlushBlocking(5000)
               └─ BLOCKS simulation until Perfetto drains buffer → fd → disk
                    └─ Perfetto handles protobuf framing, track descriptors, etc.

Finalize (simulation end):
    ├─ perfetto::TrackEvent::Flush()
    ├─ tracing_session_->FlushBlocking(10000)
    ├─ tracing_session_->StopBlocking()  // final drain to file
    └─ close(output_fd_)
```

**Result:** A single valid `.pftrace` file with correct protobuf framing, track descriptors, and all events.

---

## Implementation Steps

Execute these steps in order. Each step lists the exact files to modify, what to remove, and what to add.

---

### Step 1: Create `PerfettoCategories.h` and `PerfettoCategories.cpp`

Extract the Perfetto category registration macros into dedicated files so they exist exactly once per binary.

**Create file `PerfettoCategories.h`:**

```cpp
#ifndef PERFETTO_CATEGORIES_H
#define PERFETTO_CATEGORIES_H

#include "perfetto.h"

PERFETTO_DEFINE_CATEGORIES(
    perfetto::Category("arm.fastmodels"),
    perfetto::Category("arm.fastmodels.inst"),
    perfetto::Category("arm.fastmodels.mem"),
    perfetto::Category("arm.fastmodels.interrupt"),
    perfetto::Category("arm.fastmodels.counter")
);

#endif // PERFETTO_CATEGORIES_H
```

**Create file `PerfettoCategories.cpp`:**

```cpp
#include "PerfettoCategories.h"

PERFETTO_TRACK_EVENT_STATIC_STORAGE();
```

---

### Step 2: Rewrite `MTIPerfettoPlugin.h`

Replace the entire file. Key changes:
- Remove `BufferedEvent` struct
- Remove `PerfettoTraceBuffer` class
- Remove `event_buffer_`, `buffer_mutex_`, `EmitBufferedEvents()`, `FlushBufferToDisk()`, `WriteTraceFile()`
- Add `output_fd_`, `event_count_`, `flush_event_interval_`, `buffer_size_kb_`, `high_water_mark_percent_`
- Add `EmitInstEvent()`, `EmitMemEvent()`, `EmitInterruptBegin()`, `EmitInterruptEnd()`
- Add `EnsureTrackRegistered()` for lazy track descriptor creation

**New `MTIPerfettoPlugin.h` contents:**

```cpp
#ifndef MTI_PERFETTO_PLUGIN_H
#define MTI_PERFETTO_PLUGIN_H

#include "TraceSourceConfig.h"
#include "TimebaseConfig.h"
#include "MTIPerfettoTrackManager.h"
#include "MTI/ModelTraceInterface.h"
#include <string>
#include <memory>
#include <map>
#include <set>
#include <vector>
#include <cstdint>
#include <atomic>

// Forward declaration
namespace perfetto {
    class TracingSession;
}

/**
 * @brief MTI Perfetto plugin — streams trace events directly to file via Perfetto SDK.
 *
 * Uses Perfetto's write_into_file mode for lossless streaming. MTI callbacks
 * emit TRACE_EVENT calls directly (no intermediate buffer). A high-water-mark
 * mechanism calls FlushBlocking() every N events to drain Perfetto's internal
 * buffer to disk, blocking the simulation until the write completes.
 */
class MTIPerfettoPlugin {
public:
    /**
     * @brief Configuration for buffer management
     */
    struct BufferConfig {
        uint32_t buffer_size_kb = 32768;       ///< Perfetto buffer size (default 32MB)
        uint32_t high_water_mark_percent = 80;  ///< Flush threshold (0-100)
        uint32_t file_write_period_ms = 1000;   ///< Perfetto auto-write interval
        uint32_t estimated_bytes_per_event = 75; ///< For flush interval calculation
    };

    MTIPerfettoPlugin();
    ~MTIPerfettoPlugin();

    // Non-copyable
    MTIPerfettoPlugin(const MTIPerfettoPlugin&) = delete;
    MTIPerfettoPlugin& operator=(const MTIPerfettoPlugin&) = delete;

    /**
     * @brief Register simulation and initialize Perfetto streaming session.
     * @param sti SystemTraceInterface from simulation
     * @param config_file Path to trace source configuration JSON
     * @param output_file Path to output .pftrace file
     * @return true if registration successful
     */
    bool RegisterSimulation(MTI::SystemTraceInterface* sti,
                           const std::string& config_file,
                           const std::string& output_file);

    /**
     * @brief Emit an instruction event directly to Perfetto (called from MTI callback).
     *
     * This is the hot path. Writes a TRACE_EVENT_INSTANT and periodically
     * calls FlushBlocking() to drain the buffer to disk.
     *
     * @param ns Timestamp in nanoseconds (already converted from cycles)
     * @param pc Program counter value
     * @param core_id Core identifier (used for track UUID)
     */
    void EmitInstEvent(uint64_t ns, uint64_t pc, uint32_t core_id);

    /**
     * @brief Emit a memory access event directly to Perfetto.
     * @param ns Timestamp in nanoseconds
     * @param address Memory address
     * @param size Access size in bytes
     * @param is_read true for read, false for write
     * @param core_id Core identifier
     */
    void EmitMemEvent(uint64_t ns, uint64_t address, uint32_t size,
                      bool is_read, uint32_t core_id);

    /**
     * @brief Emit an interrupt begin event (slice start).
     * @param ns Timestamp in nanoseconds
     * @param irq_number IRQ number
     * @param core_id Core identifier
     */
    void EmitInterruptBegin(uint64_t ns, uint32_t irq_number, uint32_t core_id);

    /**
     * @brief Emit an interrupt end event (slice end).
     * @param ns Timestamp in nanoseconds
     * @param core_id Core identifier
     */
    void EmitInterruptEnd(uint64_t ns, uint32_t core_id);

    /**
     * @brief Finalize: flush all data, stop session, close file.
     * @return true if finalization successful
     */
    bool Finalize();

    TraceSourceConfigManager& GetConfigManager();
    MTIPerfettoTrackManager& GetTrackManager();
    const std::string& GetLastError() const;
    uint64_t GetEventCount() const;

    void SetTimebaseConfig(const TimebaseConfig& config);
    void SetBufferConfig(const BufferConfig& config);

private:
    TraceSourceConfigManager config_mgr_;
    MTIPerfettoTrackManager track_manager_;
    TimebaseConfig timebase_config_;
    BufferConfig buffer_config_;

    MTI::SystemTraceInterface* sti_ = nullptr;
    std::unique_ptr<perfetto::TracingSession> tracing_session_;
    std::string output_trace_file_;
    std::string last_error_;
    int output_fd_ = -1;

    std::atomic<uint64_t> event_count_{0};
    uint64_t flush_event_interval_ = 0;

    // Track which core_ids have had their track descriptors registered
    std::set<uint32_t> registered_tracks_;

    bool InitializePerfetto();
    bool ScanAndRegisterTraceSources();
    bool RegisterTraceSource(const std::string& component,
                            MTI::TraceSource* source,
                            const TraceSourceSpec& spec);

    /**
     * @brief Lazily create track descriptors for a core_id if not yet done.
     * Called on first event from a new core. NOT on the hot path after first call.
     */
    void EnsureTrackRegistered(uint32_t core_id);

    /**
     * @brief Check event count and flush if high-water mark reached.
     * Called after every EmitXxxEvent(). Blocks simulation on flush.
     */
    void MaybeFlush();

    // Map of (component, source) pair to spec for callback dispatch
    std::map<std::pair<std::string, std::string>, TraceSourceSpec> configured_sources_;
};

#endif // MTI_PERFETTO_PLUGIN_H
```

---

### Step 3: Rewrite `MTIPerfettoPlugin.cpp`

Replace the entire file. The key sections are documented below.

**New `MTIPerfettoPlugin.cpp` contents:**

```cpp
#include "MTIPerfettoPlugin.h"

#include <fcntl.h>
#include <unistd.h>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <cstring>
#include <cstdio>

// Use shared category definitions
#ifdef __has_include
#if __has_include("perfetto.h")
#include "PerfettoCategories.h"
#define PERFETTO_AVAILABLE 1
#else
#define PERFETTO_AVAILABLE 0
#endif
#else
#define PERFETTO_AVAILABLE 0
#endif

// ─── Constructor / Destructor ────────────────────────────────────────────

MTIPerfettoPlugin::MTIPerfettoPlugin() = default;

MTIPerfettoPlugin::~MTIPerfettoPlugin() {
    Finalize();
}

// ─── RegisterSimulation ──────────────────────────────────────────────────

bool MTIPerfettoPlugin::RegisterSimulation(MTI::SystemTraceInterface* sti,
                                          const std::string& config_file,
                                          const std::string& output_file) {
    sti_ = sti;
    output_trace_file_ = output_file;

    if (!sti_) {
        last_error_ = "SystemTraceInterface pointer is null";
        return false;
    }

    // Load configuration
    if (!config_mgr_.LoadConfig(config_file)) {
        last_error_ = "Failed to load trace configuration: " + config_mgr_.GetLastError();
        return false;
    }

    // Compute flush interval from buffer config
    // flush_event_interval_ = (buffer_bytes * hwm%) / (100 * bytes_per_event)
    uint64_t buffer_bytes = static_cast<uint64_t>(buffer_config_.buffer_size_kb) * 1024;
    flush_event_interval_ = (buffer_bytes * buffer_config_.high_water_mark_percent) /
                            (100 * buffer_config_.estimated_bytes_per_event);
    if (flush_event_interval_ == 0) flush_event_interval_ = 1000;

    fprintf(stderr, "[MTIPerfettoPlugin] Buffer: %u KB, HWM: %u%%, flush every %lu events\n",
            buffer_config_.buffer_size_kb,
            buffer_config_.high_water_mark_percent,
            flush_event_interval_);

    // Initialize Perfetto with write_into_file streaming
    if (!InitializePerfetto()) {
        fprintf(stderr, "[MTIPerfettoPlugin] Warning: Perfetto initialization failed\n");
        // Don't fail hard — log and continue so we can still enumerate sources
    }

    // Scan and register trace sources (placeholder for MTI API integration)
    if (!ScanAndRegisterTraceSources()) {
        last_error_ = "Failed to scan and register trace sources";
        return false;
    }

    return true;
}

// ─── InitializePerfetto (write_into_file mode) ──────────────────────────

bool MTIPerfettoPlugin::InitializePerfetto() {
#if !PERFETTO_AVAILABLE
    fprintf(stderr, "[MTIPerfettoPlugin] Perfetto SDK not available at compile time\n");
    return false;
#else
    try {
        // 1. Open output file descriptor for Perfetto streaming
        output_fd_ = open(output_trace_file_.c_str(),
                          O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (output_fd_ < 0) {
            last_error_ = "Failed to open output file: " + output_trace_file_;
            perror("[MTIPerfettoPlugin] open()");
            return false;
        }
        fprintf(stderr, "[MTIPerfettoPlugin] Opened %s (fd=%d) for streaming\n",
                output_trace_file_.c_str(), output_fd_);

        // 2. Initialize Perfetto runtime (once per process)
        perfetto::TracingInitArgs args;
        args.backends = perfetto::kInProcessBackend;
        perfetto::Tracing::Initialize(args);
        perfetto::TrackEvent::Register();

        // 3. Configure trace session
        perfetto::TraceConfig cfg;

        // Single buffer with RING_BUFFER policy — write_into_file drains it
        // before wrap-around, so no data loss.
        auto* buf_cfg = cfg.add_buffers();
        buf_cfg->set_size_kb(buffer_config_.buffer_size_kb);
        buf_cfg->set_fill_policy(
            perfetto::protos::gen::TraceConfig_BufferConfig_FillPolicy_RING_BUFFER);

        // Enable streaming to file — Perfetto manages protobuf framing
        cfg.set_write_into_file(true);
        cfg.set_file_write_period_ms(buffer_config_.file_write_period_ms);

        // Data source: track_event with our categories
        auto* ds_cfg = cfg.add_data_sources()->mutable_config();
        ds_cfg->set_name("track_event");

        perfetto::protos::gen::TrackEventConfig te_cfg;
        te_cfg.add_enabled_categories("arm.fastmodels");
        te_cfg.add_enabled_categories("arm.fastmodels.inst");
        te_cfg.add_enabled_categories("arm.fastmodels.mem");
        te_cfg.add_enabled_categories("arm.fastmodels.interrupt");
        te_cfg.add_enabled_categories("arm.fastmodels.counter");
        ds_cfg->set_track_event_config_raw(te_cfg.SerializeAsString());

        // 4. Create and start session with fd for write_into_file
        tracing_session_ = perfetto::Tracing::NewTrace();
        tracing_session_->Setup(cfg, output_fd_);
        tracing_session_->StartBlocking();

        fprintf(stderr, "[MTIPerfettoPlugin] Perfetto session started (write_into_file mode)\n");
        return true;

    } catch (const std::exception& e) {
        last_error_ = std::string("Perfetto init exception: ") + e.what();
        fprintf(stderr, "[MTIPerfettoPlugin] %s\n", last_error_.c_str());
        return false;
    }
#endif
}

// ─── Track Descriptor Registration (lazy, on first event per core) ──────

void MTIPerfettoPlugin::EnsureTrackRegistered(uint32_t core_id) {
#if PERFETTO_AVAILABLE
    if (registered_tracks_.count(core_id)) return;
    registered_tracks_.insert(core_id);

    // Register this core in the track manager (generates names)
    track_manager_.RegisterCore(core_id);

    // Instruction track
    uint64_t inst_uuid = track_manager_.GetInstTrackUUID(core_id);
    std::string inst_name = track_manager_.GetInstTrackName(core_id);
    perfetto::Track inst_track(inst_uuid);
    auto inst_desc = inst_track.Serialize();
    inst_desc.set_name(inst_name);
    perfetto::TrackEvent::SetTrackDescriptor(inst_track, inst_desc);

    // Memory track
    uint64_t mem_uuid = track_manager_.GetMemTrackUUID(core_id);
    std::string mem_name = track_manager_.GetMemTrackName(core_id);
    perfetto::Track mem_track(mem_uuid);
    auto mem_desc = mem_track.Serialize();
    mem_desc.set_name(mem_name);
    perfetto::TrackEvent::SetTrackDescriptor(mem_track, mem_desc);

    fprintf(stderr, "[MTIPerfettoPlugin] Registered tracks for core %u: INST=0x%lx MEM=0x%lx\n",
            core_id, inst_uuid, mem_uuid);
#else
    (void)core_id;
#endif
}

// ─── Event Emission (hot path — called from MTI callbacks) ──────────────

void MTIPerfettoPlugin::EmitInstEvent(uint64_t ns, uint64_t pc, uint32_t core_id) {
#if PERFETTO_AVAILABLE
    EnsureTrackRegistered(core_id);
    uint64_t uuid = track_manager_.GetInstTrackUUID(core_id);
    TRACE_EVENT_INSTANT("arm.fastmodels.inst", "Instruction",
                        perfetto::Track(uuid), ns,
                        "pc", static_cast<int64_t>(pc));
    MaybeFlush();
#else
    (void)ns; (void)pc; (void)core_id;
#endif
}

void MTIPerfettoPlugin::EmitMemEvent(uint64_t ns, uint64_t address,
                                     uint32_t size, bool is_read,
                                     uint32_t core_id) {
#if PERFETTO_AVAILABLE
    EnsureTrackRegistered(core_id);
    uint64_t uuid = track_manager_.GetMemTrackUUID(core_id);
    TRACE_EVENT_INSTANT("arm.fastmodels.mem",
                        is_read ? "MemRead" : "MemWrite",
                        perfetto::Track(uuid), ns,
                        "address", static_cast<int64_t>(address),
                        "size", static_cast<int64_t>(size));
    MaybeFlush();
#else
    (void)ns; (void)address; (void)size; (void)is_read; (void)core_id;
#endif
}

void MTIPerfettoPlugin::EmitInterruptBegin(uint64_t ns, uint32_t irq_number,
                                            uint32_t core_id) {
#if PERFETTO_AVAILABLE
    EnsureTrackRegistered(core_id);
    uint64_t uuid = track_manager_.GetInterruptTrackUUID();

    // Lazily register global interrupt track
    static bool int_track_registered = false;
    if (!int_track_registered) {
        perfetto::Track int_track(uuid);
        auto desc = int_track.Serialize();
        desc.set_name("Interrupts");
        perfetto::TrackEvent::SetTrackDescriptor(int_track, desc);
        int_track_registered = true;
    }

    TRACE_EVENT_BEGIN("arm.fastmodels.interrupt", "IRQ Handler",
                      perfetto::Track(uuid), ns,
                      "irq", static_cast<int64_t>(irq_number));
    MaybeFlush();
#else
    (void)ns; (void)irq_number; (void)core_id;
#endif
}

void MTIPerfettoPlugin::EmitInterruptEnd(uint64_t ns, uint32_t core_id) {
#if PERFETTO_AVAILABLE
    (void)core_id;
    uint64_t uuid = track_manager_.GetInterruptTrackUUID();
    TRACE_EVENT_END("arm.fastmodels.interrupt",
                    perfetto::Track(uuid), ns);
    MaybeFlush();
#else
    (void)ns; (void)core_id;
#endif
}

// ─── High-Water-Mark Flush ──────────────────────────────────────────────

void MTIPerfettoPlugin::MaybeFlush() {
#if PERFETTO_AVAILABLE
    uint64_t count = event_count_.fetch_add(1, std::memory_order_relaxed) + 1;
    if (count % flush_event_interval_ == 0) {
        fprintf(stderr, "[MTIPerfettoPlugin] High-water mark flush at %lu events\n", count);
        // BLOCK simulation until Perfetto drains buffer to file
        tracing_session_->FlushBlocking(5000 /*timeout_ms*/);
    }
#endif
}

// ─── Finalize ───────────────────────────────────────────────────────────

bool MTIPerfettoPlugin::Finalize() {
#if PERFETTO_AVAILABLE
    if (!tracing_session_) return true;  // Already finalized or never started

    try {
        fprintf(stderr, "[MTIPerfettoPlugin] Finalizing — flushing remaining events...\n");

        // Final flush to ensure all in-flight data is committed
        perfetto::TrackEvent::Flush();
        tracing_session_->FlushBlocking(10000 /*timeout_ms*/);

        // Stop session — triggers final write_into_file drain
        tracing_session_->StopBlocking();
        tracing_session_.reset();

        // Close output file
        if (output_fd_ >= 0) {
            close(output_fd_);
            fprintf(stderr, "[MTIPerfettoPlugin] Closed output fd %d\n", output_fd_);
            output_fd_ = -1;
        }

        fprintf(stderr, "[MTIPerfettoPlugin] Trace written to %s (%lu events total)\n",
                output_trace_file_.c_str(),
                event_count_.load(std::memory_order_relaxed));
        return true;

    } catch (const std::exception& e) {
        fprintf(stderr, "[MTIPerfettoPlugin] Finalize exception: %s\n", e.what());
        return false;
    }
#else
    return true;
#endif
}

// ─── Source Scanning (placeholder for MTI API) ──────────────────────────

bool MTIPerfettoPlugin::ScanAndRegisterTraceSources() {
    if (!sti_) {
        last_error_ = "SystemTraceInterface not initialized";
        return false;
    }

    fprintf(stderr, "[MTIPerfettoPlugin] Loaded %zu trace source specs from config\n",
            config_mgr_.GetTraceSources().size());
    return true;
}

bool MTIPerfettoPlugin::RegisterTraceSource(const std::string& component,
                                           MTI::TraceSource* source,
                                           const TraceSourceSpec& spec) {
    configured_sources_[{component, spec.name}] = spec;
    fprintf(stderr, "[MTIPerfettoPlugin] Registered: %s.%s\n",
            component.c_str(), spec.name.c_str());
    return true;
}

// ─── Accessors ──────────────────────────────────────────────────────────

TraceSourceConfigManager& MTIPerfettoPlugin::GetConfigManager() { return config_mgr_; }
MTIPerfettoTrackManager& MTIPerfettoPlugin::GetTrackManager() { return track_manager_; }
const std::string& MTIPerfettoPlugin::GetLastError() const { return last_error_; }
uint64_t MTIPerfettoPlugin::GetEventCount() const { return event_count_.load(std::memory_order_relaxed); }
void MTIPerfettoPlugin::SetTimebaseConfig(const TimebaseConfig& config) { timebase_config_ = config; }
void MTIPerfettoPlugin::SetBufferConfig(const BufferConfig& config) { buffer_config_ = config; }
```

---

### Step 4: Update `MTICorePlugin.h`

Remove `GetTraceBuffer()`. Add `EmitInstEvent()` forwarding. Remove dependency on the deleted `PerfettoTraceBuffer`.

**Replace the class body with:**

```cpp
#ifndef MTI_CORE_PLUGIN_H
#define MTI_CORE_PLUGIN_H

#include "MTIPerfettoPlugin.h"
#include "TraceSourceConfig.h"
#include <string>

namespace MTI {
class SystemTraceInterface;
}

class MTICorePlugin {
public:
    bool RegisterSimulation(MTI::SystemTraceInterface* sti,
                           const std::string& config_file,
                           const std::string& output_file);

    TraceSourceConfigManager& GetConfigManager() {
        return config_mgr_;
    }

    /// Emit an instruction event directly to Perfetto (no buffering).
    void EmitInstEvent(uint64_t ns, uint64_t pc, uint32_t core_id) {
        plugin_.EmitInstEvent(ns, pc, core_id);
    }

    /// Emit a memory access event directly to Perfetto.
    void EmitMemEvent(uint64_t ns, uint64_t address, uint32_t size,
                      bool is_read, uint32_t core_id) {
        plugin_.EmitMemEvent(ns, address, size, is_read, core_id);
    }

    const std::string& GetLastError() const {
        return last_error_;
    }

    bool Finalize() {
        return plugin_.Finalize();
    }

    MTIPerfettoPlugin& GetPlugin() {
        return plugin_;
    }

private:
    MTIPerfettoPlugin plugin_;
    TraceSourceConfigManager config_mgr_;
    std::string last_error_;
};

#endif // MTI_CORE_PLUGIN_H
```

---

### Step 5: Update `MTICorePlugin.cpp`

No major changes needed beyond ensuring the `RegisterSimulation` implementation still works. It should remain the same as current, just without any `GetTraceBuffer()` calls.

The existing `MTICorePlugin.cpp` should remain as-is (it doesn't call `GetTraceBuffer()`). Verify it compiles.

---

### Step 6: Update `MTIPerfettoPluginEntry_simple.cpp`

Change the `OnInstEvent()` method to call `EmitInstEvent()` instead of `BufferEvent()`. Also fix the timestamp — use the timebase config to convert cycles to nanoseconds.

**Find this code in `OnInstEvent()` (around line 268-282):**

```cpp
void MTIPerfettoTracePlugin::OnInstEvent(const MTI::EventClass *event_class,
                                        const MTI::EventRecord *record)
{
    if (!event_class || !record)
        return;

    // Extract PC from event record
    uint64_t pc = record->Get<uint64_t>(event_class, inst_pc_index_);
    
    // For now, use a placeholder cycle counter
    // In a real implementation, this would come from the system timer or event record
    static uint64_t cycle_counter = 0;
    uint64_t cycle = cycle_counter++;
    
    // Use the component_id set during RegisterSimulation (maps to core_id)
    uint32_t core_id = current_component_id_;
    
    // Buffer the event in the core plugin
    // Source name "INST" identifies instruction trace events
    core_plugin_.BufferEvent(cycle, pc, core_id, "Instruction", "INST");
}
```

**Replace it with:**

```cpp
void MTIPerfettoTracePlugin::OnInstEvent(const MTI::EventClass *event_class,
                                        const MTI::EventRecord *record)
{
    if (!event_class || !record)
        return;

    // Extract PC from event record
    uint64_t pc = record->Get<uint64_t>(event_class, inst_pc_index_);
    
    // TODO: Get real cycle count from MTI EventRecord or system timer.
    // For now, use placeholder. Replace with:
    //   uint64_t cycle = record->GetCycleCount(); // or appropriate MTI API
    static uint64_t cycle_counter = 0;
    uint64_t cycle = cycle_counter++;
    
    // Convert cycle to nanoseconds using timebase config
    // Default TimebaseConfig: 1 GHz → 1 ns/cycle
    uint64_t ns = cycle;  // At 1 GHz, cycle == nanosecond
    
    uint32_t core_id = current_component_id_;
    
    // Emit directly to Perfetto (no intermediate buffer)
    core_plugin_.EmitInstEvent(ns, pc, core_id);
}
```

---

### Step 7: Update `MTIPerfettoPluginEntry.cpp`

Apply the same callback change as Step 6.

**Find `HandleInstEvent()` (around line 236-250):**

```cpp
void MTIPerfettoPluginImpl::HandleInstEvent(const MTI::EventClass* event_class,
                                          const MTI::EventRecord* record) {
    if (!event_class || !record) {
        return;
    }
    
    // Try to extract PC field if available
    MTI::ValueIndex pc_index = event_class->GetValueIndex("PC");
    if (pc_index >= 0) {
        try {
            uint64_t pc = record->Get<uint64_t>(event_class, pc_index);
            fprintf(stderr, "[INST] PC: 0x%016lx\n", pc);
        } catch (...) {
            // Field extraction failed, continue
        }
    }
    
    // TODO: Write to Perfetto trace buffer
    // This will be done in Phase 2 when implementing Perfetto packet encoding
}
```

**Replace with:**

```cpp
void MTIPerfettoPluginImpl::HandleInstEvent(const MTI::EventClass* event_class,
                                          const MTI::EventRecord* record) {
    if (!event_class || !record) {
        return;
    }
    
    MTI::ValueIndex pc_index = event_class->GetValueIndex("PC");
    if (pc_index < 0) return;

    uint64_t pc = 0;
    try {
        pc = record->Get<uint64_t>(event_class, pc_index);
    } catch (...) {
        return;
    }

    // TODO: Get real cycle from record. Placeholder for now.
    static uint64_t cycle_counter = 0;
    uint64_t ns = cycle_counter++;  // At 1 GHz, cycle == ns

    // Emit directly to Perfetto — no buffering
    core_plugin_.Finalize();  // <-- THIS IS WRONG, see note below
    // CORRECTION: The core_plugin_ here is MTIPerfettoPlugin, not MTICorePlugin.
    // You need to call core_plugin_.EmitInstEvent(ns, pc, 0 /*core_id*/);
    // But this file uses MTIPerfettoPlugin directly, not MTICorePlugin.
    // So add EmitInstEvent forwarding or change the member type.
}
```

**IMPORTANT CORRECTION for `MTIPerfettoPluginEntry.cpp`:** This file uses `MTIPerfettoPlugin core_plugin_` directly (not `MTICorePlugin`). The `MTIPerfettoPlugin` class already has `EmitInstEvent()` in the new header. So the correct replacement is:

```cpp
void MTIPerfettoPluginImpl::HandleInstEvent(const MTI::EventClass* event_class,
                                          const MTI::EventRecord* record) {
    if (!event_class || !record) {
        return;
    }
    
    MTI::ValueIndex pc_index = event_class->GetValueIndex("PC");
    if (pc_index < 0) return;

    uint64_t pc = 0;
    try {
        pc = record->Get<uint64_t>(event_class, pc_index);
    } catch (...) {
        return;
    }

    // TODO: Get real cycle from MTI record. Placeholder for now.
    static uint64_t cycle_counter = 0;
    uint64_t ns = cycle_counter++;  // At 1 GHz, cycle == ns

    // Emit directly to Perfetto (no intermediate buffer)
    core_plugin_.EmitInstEvent(ns, pc, 0 /*core_id*/);
}
```

---

### Step 8: Update `TraceEventCallback.cpp` and `TraceEventCallback.h`

The `TraceEventCallback` class currently references `PerfettoTraceBuffer` (which we deleted) and has its own placeholder `HandleEvent()`. Since the new architecture emits events directly from the MTI callback thunks in the entry files, this class is **no longer on the critical path**. 

**Option A (recommended): Simplify the class** — Remove buffer interaction, keep it as a utility holder of component/source metadata and event counter:

In `TraceEventCallback.h`, remove `#include "MTIPerfettoPlugin.h"` header dependency on the deleted `PerfettoTraceBuffer`. Replace with forward declaration. Remove `WriteTrackDescriptor()` and related buffer methods.

In `TraceEventCallback.cpp`, remove `HandleEvent()` body that references `PerfettoTraceBuffer`. Replace with a no-op or simple counter increment.

**Option B: Delete both files** and remove from `CMakeLists.txt`. The entry point files handle callbacks directly.

Choose Option A if other code references `TraceEventCallback`. Choose Option B if nothing else uses it.

**To check:** `grep -rn "TraceEventCallback" *.cpp *.h` — if only the `.h` and `.cpp` files reference each other, delete them.

---

### Step 9: Update `CMakeLists.txt`

Add the new `PerfettoCategories.cpp` to the `mti_perfetto_core` library. Remove `TraceEventCallback.cpp` if you chose Option B in Step 8.

**Find in `CMakeLists.txt` (around line 51):**

```cmake
add_library(mti_perfetto_core
    ${PERFETTO_SDK_DIR}/perfetto.cc
    TraceSourceConfig.cpp
    TraceSourceConfig.h
    MTIPerfettoPlugin.cpp
    MTIPerfettoPlugin.h
    MTIPerfettoTrackManager.cpp
    MTIPerfettoTrackManager.h
    TimebaseConfig.h
    TraceEventCallback.cpp
    TraceEventCallback.h
)
```

**Replace with:**

```cmake
add_library(mti_perfetto_core
    ${PERFETTO_SDK_DIR}/perfetto.cc
    PerfettoCategories.cpp
    PerfettoCategories.h
    TraceSourceConfig.cpp
    TraceSourceConfig.h
    MTIPerfettoPlugin.cpp
    MTIPerfettoPlugin.h
    MTIPerfettoTrackManager.cpp
    MTIPerfettoTrackManager.h
    TimebaseConfig.h
)
```

(Remove `TraceEventCallback.cpp` and `TraceEventCallback.h` if deleting them.)

---

### Step 10: Remove `PERFETTO_DEFINE_CATEGORIES` from `MTIPerfettoPlugin.cpp`

This was done in Step 3 (the rewrite). Verify that the new `MTIPerfettoPlugin.cpp` includes `PerfettoCategories.h` instead of defining categories inline. The `#include "PerfettoCategories.h"` in Step 3's code already handles this.

---

### Step 11: Update Tests

The test file `tests/common/trace_generator.cc` is a **separate binary** from the plugin, so it keeps its own `PERFETTO_DEFINE_CATEGORIES` and `PERFETTO_TRACK_EVENT_STATIC_STORAGE()`. No changes needed there.

The unit test `test_mti_plugin_core.cpp` may reference `PerfettoTraceBuffer` or `BufferEvent`. Check and update:

```bash
grep -n "PerfettoTraceBuffer\|BufferedEvent\|GetTraceBuffer\|BufferEvent\|event_buffer" test_mti_plugin_core.cpp
```

Remove or update any tests that reference deleted types. Add tests for the new `EmitInstEvent()` / `MaybeFlush()` behavior if feasible in a unit test context (may require a mock Perfetto session).

---

## File Summary

| File | Action | What Changes |
|---|---|---|
| `PerfettoCategories.h` | **CREATE** | Shared `PERFETTO_DEFINE_CATEGORIES` |
| `PerfettoCategories.cpp` | **CREATE** | `PERFETTO_TRACK_EVENT_STATIC_STORAGE()` |
| `MTIPerfettoPlugin.h` | **REWRITE** | Remove `PerfettoTraceBuffer`, `BufferedEvent`, buffer members. Add `EmitInstEvent()`, `EmitMemEvent()`, `EmitInterruptBegin/End()`, `EnsureTrackRegistered()`, `MaybeFlush()`, `output_fd_`, `event_count_`, `flush_event_interval_`, `BufferConfig` |
| `MTIPerfettoPlugin.cpp` | **REWRITE** | Remove all old buffer/emit/write code. New `InitializePerfetto()` with `write_into_file`, direct emit methods, `MaybeFlush()` with `FlushBlocking()`, simple `Finalize()` |
| `MTICorePlugin.h` | **REWRITE** | Remove `GetTraceBuffer()`. Add `EmitInstEvent()`, `EmitMemEvent()` forwarding |
| `MTICorePlugin.cpp` | **NO CHANGE** | Verify it compiles |
| `MTIPerfettoPluginEntry_simple.cpp` | **MODIFY** | `OnInstEvent()`: call `EmitInstEvent()` instead of `BufferEvent()` |
| `MTIPerfettoPluginEntry.cpp` | **MODIFY** | `HandleInstEvent()`: call `EmitInstEvent()` instead of placeholder |
| `TraceEventCallback.h` | **DELETE or SIMPLIFY** | Remove `PerfettoTraceBuffer` dependency |
| `TraceEventCallback.cpp` | **DELETE or SIMPLIFY** | Remove buffer interaction |
| `CMakeLists.txt` | **MODIFY** | Add `PerfettoCategories.cpp/.h`, optionally remove `TraceEventCallback.*` |
| `test_mti_plugin_core.cpp` | **MODIFY** | Update refs to deleted types |

## Validation After Implementation

```bash
# 1. Build
cd build && cmake .. -DFM_INSTALL_DIR=/path/to/FastModels && cmake --build . 2>&1

# 2. Check no references to deleted types
grep -rn "PerfettoTraceBuffer\|BufferedEvent\|event_buffer_\|FlushBufferToDisk\|EmitBufferedEvents\|WriteTraceFile" *.cpp *.h

# 3. Run simulation (generates perfetto_trace.pftrace via write_into_file)
./run.sh

# 4. Validate trace file is valid protobuf
./perfetto/tools/traceconv text perfetto_trace.pftrace | head -50

# 5. Verify track descriptors
echo "SELECT DISTINCT name FROM track;" | ./perfetto/tools/trace_processor_shell perfetto_trace.pftrace

# 6. Verify event count
echo "SELECT COUNT(*) FROM slice;" | ./perfetto/tools/trace_processor_shell perfetto_trace.pftrace

# 7. Load in Perfetto UI: https://ui.perfetto.dev
```

## Key Invariants to Verify

1. `PERFETTO_DEFINE_CATEGORIES` appears exactly **once** in the plugin binary (in `PerfettoCategories.h`, included by `PerfettoCategories.cpp` and `MTIPerfettoPlugin.cpp`).
2. `PERFETTO_TRACK_EVENT_STATIC_STORAGE()` appears exactly **once** in the plugin binary (in `PerfettoCategories.cpp`).
3. `tracing_session_->Setup(cfg, output_fd_)` is called with a valid fd and `cfg.write_into_file() == true`.
4. `FlushBlocking()` is called every `flush_event_interval_` events in `MaybeFlush()`.
5. `Finalize()` calls `FlushBlocking()` then `StopBlocking()` then `close(output_fd_)` in that order.
6. Track descriptors are set via `SetTrackDescriptor()` before their first use in `TRACE_EVENT_INSTANT()`.
7. No code calls `ReadTraceBlocking()` — file writing is handled entirely by Perfetto's `write_into_file` mechanism.
