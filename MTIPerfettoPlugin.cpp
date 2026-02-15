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
    if (trace_buf_) {
        if (!trace_buf_->Flush()) {
            fprintf(stderr, "[MTIPerfettoPlugin] Warning: failed to flush final trace buffer: %s\n",
                   trace_buf_->GetLastError().c_str());
            return false;
        }
    }
    return true;
}
