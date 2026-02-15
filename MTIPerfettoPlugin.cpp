#include "MTIPerfettoPlugin.h"
#include <fstream>
#include <iostream>
#include <algorithm>
#include <cstring>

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
    
    // Check if write would overflow
    if (current_pos_ + size > buffer_size_) {
        last_error_ = "Buffer overflow: insufficient space for write";
        return false;
    }
    
    // Copy data to buffer
    std::memcpy(buffer_.data() + current_pos_, data, size);
    current_pos_ += size;
    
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

bool MTIPerfettoPlugin::RegisterSimulation(MTI::SystemTraceInterface* sti,
                                          const std::string& config_file,
                                          const std::string& output_file) {
    sti_ = sti;
    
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

bool MTIPerfettoPlugin::Finalize() {
    // Phase 2: Emit all buffered events to Perfetto before finalizing
    // This is called when simulation ends
    fprintf(stderr, "[MTIPerfettoPlugin::Finalize] Finalizing trace with %zu buffered events\n",
            event_buffer_.size());
    
    if (!event_buffer_.empty()) {
        if (!EmitBufferedEvents()) {
            fprintf(stderr, "[MTIPerfettoPlugin::Finalize] Warning: failed to emit buffered events\n");
        }
    }
    
    if (trace_buf_) {
        if (!trace_buf_->Flush()) {
            fprintf(stderr, "[MTIPerfettoPlugin] Warning: failed to flush final trace buffer: %s\n",
                   trace_buf_->GetLastError().c_str());
            return false;
        }
    }
    return true;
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
        event_buffer_.push_back(BufferedEvent(ns, pc, core_id, event_name, source_name));
    }
    
    // Progress indicator for very high event counts
    if (event_buffer_.size() % 100000 == 0) {
        fprintf(stderr, "[MTIPerfettoPlugin] Buffered %zu events so far...\n", 
                event_buffer_.size());
    }
}

bool MTIPerfettoPlugin::EmitBufferedEvents() {
    // Step 1: Sort events by timestamp (matching test scenario pattern)
    fprintf(stderr, "[MTIPerfettoPlugin::EmitBufferedEvents] Sorting %zu events by timestamp...\n",
            event_buffer_.size());
    
    std::stable_sort(event_buffer_.begin(), event_buffer_.end(),
                     [](const BufferedEvent& a, const BufferedEvent& b) {
                         return a.ns < b.ns;
                     });
    
    // Step 2: Create track descriptors (matching test scenario pattern)
    CreateTrackDescriptors();
    
    // Step 3: Emit events to Perfetto
    // For now, just log that we would emit to Perfetto
    // Phase 2b will implement actual Perfetto SDK calls
    fprintf(stderr, "[MTIPerfettoPlugin::EmitBufferedEvents] Ready to emit %zu events to Perfetto\n",
            event_buffer_.size());
    
    // Count by event type
    size_t inst_events = 0, mem_events = 0, other_events = 0;
    for (const auto& evt : event_buffer_) {
        if (evt.source_name == "INST") inst_events++;
        else if (evt.source_name == "MEMACCESS") mem_events++;
        else other_events++;
    }
    
    fprintf(stderr, "  Events: INST=%zu, MEM=%zu, OTHER=%zu\n",
            inst_events, mem_events, other_events);
    
    return true;
}

size_t MTIPerfettoPlugin::GetBufferedEventCount() const {
    return event_buffer_.size();
}

MTIPerfettoTrackManager& MTIPerfettoPlugin::GetTrackManager() {
    return track_manager_;
}

void MTIPerfettoPlugin::SetTimebaseConfig(const TimebaseConfig& config) {
    timebase_config_ = config;
    fprintf(stderr, "[MTIPerfettoPlugin] Timebase set: %.1f GHz, cycle_offset=%lu\n",
            timebase_config_.frequency_hz / 1e9, timebase_config_.cycle_offset);
}

bool MTIPerfettoPlugin::InitializePerfetto() {
    // Step 1: Initialize Perfetto SDK (Phase 2b)
    // This will be implemented with actual Perfetto SDK calls
    fprintf(stderr, "[MTIPerfettoPlugin::InitializePerfetto] Perfetto initialization stub\n");
    return true;
}

bool MTIPerfettoPlugin::CreateTrackDescriptors() {
    // Step 1: Collect all unique cores from buffered events
    std::vector<uint32_t> cores = track_manager_.GetRegisteredCores();
    
    fprintf(stderr, "[MTIPerfettoPlugin::CreateTrackDescriptors] Creating descriptors for %zu cores\n",
            cores.size());
    
    // Step 2: For each core, we would call Perfetto::SetTrackDescriptor
    // This will be implemented with actual Perfetto SDK calls (Phase 2b)
    for (uint32_t core_id : cores) {
        uint64_t inst_uuid = track_manager_.GetInstTrackUUID(core_id);
        std::string inst_name = track_manager_.GetInstTrackName(core_id);
        fprintf(stderr, "  Core %u: INST track 0x%lx (%s)\n", 
                core_id, inst_uuid, inst_name.c_str());
    }
    
    return true;
}

bool MTIPerfettoPlugin::WriteTraceFile() {
    // This will write the final trace file (Phase 2b)
    fprintf(stderr, "[MTIPerfettoPlugin::WriteTraceFile] Trace file write stub\n");
}
