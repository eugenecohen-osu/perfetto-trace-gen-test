#include "MTIPerfettoPlugin.h"
#include <fstream>
#include <iostream>
#include <algorithm>
#include <cstring>

// Perfetto SDK integration (Phase 2b)
#ifdef __has_include
#if __has_include("perfetto.h")
#include "perfetto.h"
#define PERFETTO_AVAILABLE 1
#else
#define PERFETTO_AVAILABLE 0
#endif
#else
#define PERFETTO_AVAILABLE 0
#endif

#if PERFETTO_AVAILABLE
// Define trace categories for Perfetto
PERFETTO_DEFINE_CATEGORIES(
    perfetto::Category("arm.fastmodels"),
    perfetto::Category("arm.fastmodels.inst"),
    perfetto::Category("arm.fastmodels.mem"),
    perfetto::Category("arm.fastmodels.interrupt"),
    perfetto::Category("arm.fastmodels.counter")
);

PERFETTO_TRACK_EVENT_STATIC_STORAGE();
#endif

// PerfettoTraceBuffer implementation
PerfettoTraceBuffer::PerfettoTraceBuffer(size_t buffer_size, 
                                       unsigned int high_water_mark_percent,
                                       const std::string& output_file)
    : current_pos_(0),
      buffer_size_(buffer_size),
      high_water_mark_percent_(high_water_mark_percent),
      output_file_(output_file) {
    
    // Clamp high-water mark to valid range
    if (high_water_mark_percent_ > 100) {
        high_water_mark_percent_ = 100;
    }
    
    buffer_.resize(buffer_size_);
}

PerfettoTraceBuffer::~PerfettoTraceBuffer() {
    // Flush any remaining data
    Flush();
}

bool PerfettoTraceBuffer::Write(const void* data, size_t size) {
    if (!data || size == 0) {
        return true; // Nothing to write
    }
    
    // If single write exceeds buffer, split into multiple writes
    if (size > buffer_size_) {
        size_t offset = 0;
        while (offset < size) {
            size_t chunk_size = std::min(buffer_size_, size - offset);
            if (!Write(static_cast<const uint8_t*>(data) + offset, chunk_size)) {
                return false;
            }
            offset += chunk_size;
        }
        return true;
    }
    
    // Check if write would overflow, and flush if needed
    while (current_pos_ + size > buffer_size_) {
        unsigned int usage_before = GetUsagePercent();
        
        if (!Flush()) {
            last_error_ = "Failed to flush buffer before write";
            return false;
        }
        
        fprintf(stderr, "[PerfettoTraceBuffer] Auto-flushed at %u%% usage (%zu bytes), ready for next batch\n",
                usage_before, current_pos_);
        
        // Reset position after successful flush
        current_pos_ = 0;
        
        // If buffer is still too small, this is an unrecoverable error
        if (size > buffer_size_) {
            last_error_ = "Single write exceeds buffer size even after flush";
            return false;
        }
    }
    
    // Copy data to buffer
    std::memcpy(buffer_.data() + current_pos_, data, size);
    current_pos_ += size;
    
    // Check if we've reached high-water mark
    if (IsHighWaterMarkReached()) {
        unsigned int usage = GetUsagePercent();
        fprintf(stderr, "[PerfettoTraceBuffer] High-water mark reached at %u%% (%zu/%zu bytes)\n",
                usage, current_pos_, buffer_size_);
        
        // Flush automatically when high-water mark is reached
        if (!Flush()) {
            last_error_ = "Failed to auto-flush at high-water mark";
            return false;
        }
        
        fprintf(stderr, "[PerfettoTraceBuffer] Auto-flushed, buffer reset for next batch\n");
        current_pos_ = 0;
    }
    
    return true;
}

bool PerfettoTraceBuffer::Flush() {
    if (current_pos_ == 0) {
        return true; // Nothing to flush
    }
    
    if (!WriteToFile()) {
        last_error_ = "Failed to write buffer to file: " + output_file_;
        return false;
    }
    
    // Reset buffer position but keep it allocated
    current_pos_ = 0;
    
    return true;
}

bool PerfettoTraceBuffer::WriteToFile() {
    std::ofstream file(output_file_, std::ios::binary | std::ios::app);
    if (!file.is_open()) {
        last_error_ = "Failed to open output file: " + output_file_;
        return false;
    }
    
    file.write(reinterpret_cast<const char*>(buffer_.data()), current_pos_);
    
    if (!file.good()) {
        last_error_ = "Failed to write data to output file";
        return false;
    }
    
    file.close();
    return true;
}

unsigned int PerfettoTraceBuffer::GetUsagePercent() const {
    if (buffer_size_ == 0) {
        return 0;
    }
    return (current_pos_ * 100) / buffer_size_;
}

bool PerfettoTraceBuffer::IsHighWaterMarkReached() const {
    return GetUsagePercent() >= high_water_mark_percent_;
}

const std::string& PerfettoTraceBuffer::GetLastError() const {
    return last_error_;
}

// MTIPerfettoPlugin implementation
MTIPerfettoPlugin::MTIPerfettoPlugin()
    : sti_(nullptr) {
}

MTIPerfettoPlugin::~MTIPerfettoPlugin() {
    Finalize();
}

bool MTIPerfettoPlugin::Finalize() {
    // Emit any buffered events to Perfetto
    EmitBufferedEvents();
    
    // Write the trace file
    WriteTraceFile();
    
    return true;
}

bool MTIPerfettoPlugin::RegisterSimulation(MTI::SystemTraceInterface* sti,
                                          const std::string& config_file,
                                          const std::string& output_file) {
    sti_ = sti;
    output_trace_file_ = output_file;
    
    if (!sti_) {
        last_error_ = "SystemTraceInterface pointer is null";
        return false;
    }
    
    // Load configuration from JSON file
    if (!config_mgr_.LoadConfig(config_file)) {
        last_error_ = "Failed to load trace configuration: " + config_mgr_.GetLastError();
        return false;
    }
    
    // Create trace buffer (10MB buffer with 80% high-water mark)
    const size_t BUFFER_SIZE = 10 * 1024 * 1024;
    const unsigned int HWM_PERCENT = 80;
    
    trace_buf_.reset(new PerfettoTraceBuffer(BUFFER_SIZE, HWM_PERCENT, output_file));
    
    // Initialize Perfetto SDK (Phase 2b)
    if (!InitializePerfetto()) {
        fprintf(stderr, "[MTIPerfettoPlugin] Warning: Perfetto initialization failed, trace emission disabled\n");
        // Don't fail - callbacks can still buffer events even if Perfetto SDK not available
    }
    
    // Scan and register trace sources
    if (!ScanAndRegisterTraceSources()) {
        last_error_ = "Failed to scan and register trace sources";
        return false;
    }
    
    return true;
}

bool MTIPerfettoPlugin::ScanAndRegisterTraceSources() {
    if (!sti_) {
        last_error_ = "SystemTraceInterface not initialized";
        return false;
    }
    
    // The MTI API typically requires iterating through components
    // For now, we'll document the pattern - actual implementation depends on 
    // the specific MTI version's API
    
    // Pseudocode pattern:
    // for (int comp_idx = 0; comp_idx < sti_->GetNumComponents(); ++comp_idx) {
    //     MTI::ComponentTraceInterface* cti = sti_->GetComponent(comp_idx);
    //     std::string component_name = cti->GetName();
    //     
    //     int num_sources = cti->GetNumTraceSources();
    //     for (int src_idx = 0; src_idx < num_sources; ++src_idx) {
    //         MTI::TraceSource* source = cti->GetTraceSource(src_idx);
    //         std::string source_name = source->GetName();
    //         
    //         // Find matches in configuration
    //         auto matches = config_mgr_.FindMatches(component_name, source_name);
    //         for (const auto& spec : matches) {
    //             RegisterTraceSource(component_name, source, spec);
    //         }
    //     }
    // }
    
    // For this implementation, we'll return true and log that this needs MTI API specifics
    fprintf(stderr, "[MTIPerfettoPlugin] Trace source scanning requires MTI API integration\n");
    fprintf(stderr, "[MTIPerfettoPlugin] Loaded %zu trace source specifications from config\n",
            config_mgr_.GetTraceSources().size());
    
    return true;
}

bool MTIPerfettoPlugin::RegisterTraceSource(const std::string& component,
                                           MTI::TraceSource* source,
                                           const TraceSourceSpec& spec) {
    // This method will register a callback for the trace source
    // Actual implementation depends on MTI API and callback pattern
    
    // Store the spec for later callback dispatch
    configured_sources_[{component, spec.name}] = spec;
    
    fprintf(stderr, "[MTIPerfettoPlugin] Registered trace source: %s.%s (%s)\n",
            component.c_str(), spec.name.c_str(), spec.name.c_str());
    
    return true;
}

TraceSourceConfigManager& MTIPerfettoPlugin::GetConfigManager() {
    return config_mgr_;
}

PerfettoTraceBuffer* MTIPerfettoPlugin::GetTraceBuffer() {
    return trace_buf_.get();
}

const std::string& MTIPerfettoPlugin::GetLastError() const {
    return last_error_;
}

bool MTIPerfettoPlugin::InitializePerfetto() {
#if !PERFETTO_AVAILABLE
    fprintf(stderr, "[MTIPerfettoPlugin::InitializePerfetto] Perfetto SDK not available\n");
    return false;
#else
    try {
        fprintf(stderr, "[MTIPerfettoPlugin::InitializePerfetto] Initializing Perfetto SDK...\n");
        
        // Initialize Perfetto tracing (Phase 2b)
        perfetto::TracingInitArgs args;
        args.backends = perfetto::kInProcessBackend;
        perfetto::Tracing::Initialize(args);
        perfetto::TrackEvent::Register();
        
        fprintf(stderr, "[MTIPerfettoPlugin::InitializePerfetto] ✓ Perfetto SDK initialized\n");
        
        // Setup tracing session
        perfetto::TraceConfig cfg;
        cfg.add_buffers()->set_size_kb(16384);  // 16MB trace buffer
        
        auto* ds_cfg = cfg.add_data_sources()->mutable_config();
        ds_cfg->set_name("track_event");
        
        // Enable ARM FastModels trace categories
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
        
        fprintf(stderr, "[MTIPerfettoPlugin::InitializePerfetto] ✓ Tracing session started\n");
        return true;
    } catch (const std::exception& e) {
        fprintf(stderr, "[MTIPerfettoPlugin::InitializePerfetto] Exception: %s\n", e.what());
        return false;
    }
#endif
}

bool MTIPerfettoPlugin::CreateTrackDescriptors() {
#if !PERFETTO_AVAILABLE
    return true;  // Skip if Perfetto not available
#else
    try {
        // Step 1: Collect all unique cores from buffered events
        std::vector<uint32_t> cores = track_manager_.GetRegisteredCores();
        
        fprintf(stderr, "[MTIPerfettoPlugin::CreateTrackDescriptors] Creating descriptors for %zu cores\n",
                cores.size());
        
        // Step 2: Create track descriptors for each core (Phase 2b with Perfetto)
        for (uint32_t core_id : cores) {
            // INST track descriptor
            uint64_t inst_uuid = track_manager_.GetInstTrackUUID(core_id);
            std::string inst_name = track_manager_.GetInstTrackName(core_id);
            perfetto::Track inst_track(inst_uuid);
            auto inst_desc = inst_track.Serialize();
            inst_desc.set_name(inst_name);
            perfetto::TrackEvent::SetTrackDescriptor(inst_track, inst_desc);
            
            fprintf(stderr, "  Core %u: INST track 0x%lx (%s)\n", 
                    core_id, inst_uuid, inst_name.c_str());
            
            // MEM track descriptor
            uint64_t mem_uuid = track_manager_.GetMemTrackUUID(core_id);
            std::string mem_name = track_manager_.GetMemTrackName(core_id);
            perfetto::Track mem_track(mem_uuid);
            auto mem_desc = mem_track.Serialize();
            mem_desc.set_name(mem_name);
            perfetto::TrackEvent::SetTrackDescriptor(mem_track, mem_desc);
        }
        
        return true;
    } catch (const std::exception& e) {
        fprintf(stderr, "[MTIPerfettoPlugin::CreateTrackDescriptors] Exception: %s\n", e.what());
        return false;
    }
#endif
}

bool MTIPerfettoPlugin::FlushBufferToDisk() {
    if (event_buffer_.empty()) {
        return true;  // Nothing to flush
    }
    
#if !PERFETTO_AVAILABLE
    fprintf(stderr, "[MTIPerfettoPlugin::FlushBufferToDisk] Perfetto SDK not available, skipping flush\n");
    event_buffer_.clear();
    return true;
#else
    if (!tracing_session_) {
        fprintf(stderr, "[MTIPerfettoPlugin::FlushBufferToDisk] Tracing session not initialized\n");
        return false;
    }
    
    try {
        size_t num_events = event_buffer_.size();
        fprintf(stderr, "[MTIPerfettoPlugin::FlushBufferToDisk] Flushing %zu events to disk...\n", num_events);
        
        // Sort events by timestamp
        std::stable_sort(event_buffer_.begin(), event_buffer_.end(),
                         [](const BufferedEvent& a, const BufferedEvent& b) {
                             return a.ns < b.ns;
                         });
        
        // Emit sorted events to Perfetto
        for (const auto& evt : event_buffer_) {
            if (evt.source_name == "INST") {
                uint64_t inst_uuid = track_manager_.GetInstTrackUUID(evt.core_id);
                TRACE_EVENT_INSTANT("arm.fastmodels.inst", "Instruction",
                                    perfetto::Track(inst_uuid),
                                    evt.ns,
                                    "pc", static_cast<int64_t>(evt.pc));
            } else if (evt.source_name == "MEMACCESS") {
                uint64_t mem_uuid = track_manager_.GetMemTrackUUID(evt.core_id);
                TRACE_EVENT_INSTANT("arm.fastmodels.mem", "MemAccess",
                                    perfetto::Track(mem_uuid),
                                    evt.ns,
                                    "address", static_cast<int64_t>(evt.metadata));
            }
        }
        
        // Flush Perfetto events to internal buffer
        perfetto::TrackEvent::Flush();
        
        // Read trace data from Perfetto
        std::vector<char> trace_data = tracing_session_->ReadTraceBlocking();
        
        fprintf(stderr, "[MTIPerfettoPlugin::FlushBufferToDisk] Read %zu bytes from Perfetto session\n",
                trace_data.size());
        
        // Write to our PerfettoTraceBuffer (handles auto-flush at high-water mark)
        if (!trace_buf_->Write(trace_data.data(), trace_data.size())) {
            fprintf(stderr, "[MTIPerfettoPlugin::FlushBufferToDisk] Error writing to buffer: %s\n",
                    trace_buf_->GetLastError().c_str());
            return false;
        }
        
        // Clear event buffer for next batch
        event_buffer_.clear();
        
        fprintf(stderr, "[MTIPerfettoPlugin::FlushBufferToDisk] ✓ Flushed batch to disk\n");
        return true;
        
    } catch (const std::exception& e) {
        fprintf(stderr, "[MTIPerfettoPlugin::FlushBufferToDisk] Exception: %s\n", e.what());
        return false;
    }
#endif
}

bool MTIPerfettoPlugin::EmitBufferedEvents() {
#if !PERFETTO_AVAILABLE
    fprintf(stderr, "[MTIPerfettoPlugin::EmitBufferedEvents] Perfetto SDK not available\n");
    return true;  // Not fatal, just log
#else
    if (!tracing_session_) {
        fprintf(stderr, "[MTIPerfettoPlugin::EmitBufferedEvents] Tracing session not initialized\n");
        return false;
    }
    
    try {
        // Step 1: Sort events by timestamp (matching test scenario pattern)
        fprintf(stderr, "[MTIPerfettoPlugin::EmitBufferedEvents] Sorting %zu events by timestamp...\n",
                event_buffer_.size());
        
        std::stable_sort(event_buffer_.begin(), event_buffer_.end(),
                         [](const BufferedEvent& a, const BufferedEvent& b) {
                             return a.ns < b.ns;
                         });
        
        // Step 2: Create track descriptors
        CreateTrackDescriptors();
        
        // Step 3: Emit events to Perfetto (Phase 2b implementation)
        fprintf(stderr, "[MTIPerfettoPlugin::EmitBufferedEvents] Emitting %zu events to Perfetto...\n",
                event_buffer_.size());
        
        size_t inst_events = 0, mem_events = 0, other_events = 0;
        
        for (const auto& evt : event_buffer_) {
            if (evt.source_name == "INST") {
                // Instruction event (zero-duration instant)
                uint64_t inst_uuid = track_manager_.GetInstTrackUUID(evt.core_id);
                TRACE_EVENT_INSTANT("arm.fastmodels.inst", "Instruction",
                                    perfetto::Track(inst_uuid),
                                    evt.ns,
                                    "pc", static_cast<int64_t>(evt.pc));
                inst_events++;
                
            } else if (evt.source_name == "MEMACCESS") {
                // Memory access event (zero-duration instant)
                uint64_t mem_uuid = track_manager_.GetMemTrackUUID(evt.core_id);
                TRACE_EVENT_INSTANT("arm.fastmodels.mem", "MemAccess",
                                    perfetto::Track(mem_uuid),
                                    evt.ns,
                                    "address", static_cast<int64_t>(evt.metadata));
                mem_events++;
                
            } else {
                // Other events
                other_events++;
            }
        }
        
        fprintf(stderr, "  Emitted: INST=%zu, MEM=%zu, OTHER=%zu\n",
                inst_events, mem_events, other_events);
        
        // Flush events to Perfetto internal buffer
        perfetto::TrackEvent::Flush();
        
        fprintf(stderr, "[MTIPerfettoPlugin::EmitBufferedEvents] ✓ Events flushed to Perfetto\n");
        return true;
    } catch (const std::exception& e) {
        fprintf(stderr, "[MTIPerfettoPlugin::EmitBufferedEvents] Exception: %s\n", e.what());
        return false;
    }
#endif
}

bool MTIPerfettoPlugin::WriteTraceFile() {
#if !PERFETTO_AVAILABLE
    fprintf(stderr, "[MTIPerfettoPlugin::WriteTraceFile] Perfetto SDK not available\n");
    return true;  // Not fatal
#else
    if (!tracing_session_) {
        fprintf(stderr, "[MTIPerfettoPlugin::WriteTraceFile] Tracing session already finalized, skipping write\n");
        return true;  // Already written
    }
    
    try {
        fprintf(stderr, "[MTIPerfettoPlugin::WriteTraceFile] Stopping tracing session...\n");
        
        // Stop tracing and read trace data
        tracing_session_->StopBlocking();
        std::vector<char> trace_data = tracing_session_->ReadTraceBlocking();
        
        fprintf(stderr, "[MTIPerfettoPlugin::WriteTraceFile] ✓ Trace session stopped (%zu bytes)\n",
                trace_data.size());
        
        // Clear the session pointer to make this function idempotent
        tracing_session_.reset();
        
        // Write to file
        if (trace_data.empty()) {
            fprintf(stderr, "[MTIPerfettoPlugin::WriteTraceFile] Warning: Trace data is empty\n");
        }
        
        std::ofstream output(output_trace_file_, std::ios::binary);
        if (!output.is_open()) {
            fprintf(stderr, "[MTIPerfettoPlugin::WriteTraceFile] Error: Cannot open %s for writing\n",
                    output_trace_file_.c_str());
            return false;
        }
        
        output.write(&trace_data[0], std::streamsize(trace_data.size()));
        output.close();
        
        fprintf(stderr, "[MTIPerfettoPlugin::WriteTraceFile] ✓ Trace written to %s\n",
                output_trace_file_.c_str());
        fprintf(stderr, "[MTIPerfettoPlugin::WriteTraceFile] File size: %zu bytes\n", trace_data.size());
        
        return true;
    } catch (const std::exception& e) {
        fprintf(stderr, "[MTIPerfettoPlugin::WriteTraceFile] Exception: %s\n", e.what());
        return false;
    }
#endif
}


// Phase 2 methods: Event buffering and emission

void MTIPerfettoPlugin::BufferEvent(uint64_t cycle, uint64_t pc, uint32_t core_id,
                                    const std::string& event_name,
                                    const std::string& source_name) {
    // Convert cycle to nanoseconds
    uint64_t ns = timebase_config_.CycleToNs(cycle);
    
    // Register core if not seen before (for track naming)
    track_manager_.RegisterCore(core_id);
    
    // Add event to buffer (thread-safe)
    {
        std::lock_guard<std::mutex> lock(buffer_mutex_);
        BufferedEvent evt(ns, pc, core_id, event_name, source_name);
        event_buffer_.push_back(evt);
        
        // Periodic flush threshold: 1M events
        // This keeps both memory usage and Perfetto session size bounded
        static const size_t FLUSH_THRESHOLD = 1000000;
        if (event_buffer_.size() % FLUSH_THRESHOLD == 0 && event_buffer_.size() > 0) {
            fprintf(stderr, "[MTIPerfettoPlugin] Event buffer threshold reached (%zu events), flushing to disk...\n",
                    event_buffer_.size());
            
            // Note: FlushBufferToDisk modifies event_buffer_ (clears it), but we're holding the lock
            // This is safe because callbacks are single-threaded by MTI design
            if (!FlushBufferToDisk()) {
                fprintf(stderr, "[MTIPerfettoPlugin] Warning: Flush failed, attempting to continue\n");
                // Don't fail - continue buffering even if flush had issues
            }
        } else if (event_buffer_.size() % 100000 == 0) {
            // Progress indicator every 100K events
            fprintf(stderr, "[MTIPerfettoPlugin] Buffered %zu events so far...\n", 
                    event_buffer_.size());
        }
    }
}
