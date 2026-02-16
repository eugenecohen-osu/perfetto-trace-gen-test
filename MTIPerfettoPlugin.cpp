#include "MTIPerfettoPlugin.h"

#include <fcntl.h>
#include <unistd.h>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <cstring>
#include <cstdio>

// Use shared category definitions (defines PERFETTO_AVAILABLE)
#include "PerfettoCategories.h"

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

    // Scan and register trace sources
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
    if (is_read) {
        TRACE_EVENT_INSTANT("arm.fastmodels.mem", "MemRead",
                            perfetto::Track(uuid), ns,
                            "address", static_cast<int64_t>(address),
                            "size", static_cast<int64_t>(size));
    } else {
        TRACE_EVENT_INSTANT("arm.fastmodels.mem", "MemWrite",
                            perfetto::Track(uuid), ns,
                            "address", static_cast<int64_t>(address),
                            "size", static_cast<int64_t>(size));
    }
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
    (void)source;
    return true;
}

// ─── Accessors ──────────────────────────────────────────────────────────

TraceSourceConfigManager& MTIPerfettoPlugin::GetConfigManager() { return config_mgr_; }
MTIPerfettoTrackManager& MTIPerfettoPlugin::GetTrackManager() { return track_manager_; }
const std::string& MTIPerfettoPlugin::GetLastError() const { return last_error_; }
uint64_t MTIPerfettoPlugin::GetEventCount() const { return event_count_.load(std::memory_order_relaxed); }
void MTIPerfettoPlugin::SetTimebaseConfig(const TimebaseConfig& config) { timebase_config_ = config; }
void MTIPerfettoPlugin::SetBufferConfig(const BufferConfig& config) { buffer_config_ = config; }
