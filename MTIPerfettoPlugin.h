#ifndef MTI_PERFETTO_PLUGIN_H
#define MTI_PERFETTO_PLUGIN_H

#include "TraceSourceConfig.h"
#include "TimebaseConfig.h"
#include "MTIPerfettoTrackManager.h"
// Include actual MTI headers instead of forward declarations
// This ensures full type definitions are available for templates
#include "MTI/ModelTraceInterface.h"
#include <string>
#include <memory>
#include <map>
#include <vector>
#include <cstdint>
#include <mutex>

// Forward declaration of Perfetto types to avoid heavy includes in plugin
namespace perfetto {
    class TracingSession;
}  // namespace perfetto

/**
 * @brief Single buffered event from MTI trace source
 *
 * Events are collected during callbacks in cycles, then converted to
 * nanoseconds and emitted to Perfetto after simulation completes.
 * This approach matches the test scenario pattern from trace_generator.cc.
 */
struct BufferedEvent {
    uint64_t ns;              ///< Timestamp in nanoseconds (from cycles)
    uint64_t pc;              ///< Program counter (primarily for INST events)
    uint32_t core_id;         ///< Core identifier
    std::string event_name;   ///< Event type ("Instruction", "Memory", etc.)
    std::string source_name;  ///< Trace source name ("INST", "MEMACCESS", etc.)
    
    // Optional fields for richer semantics
    uint64_t metadata;        ///< Additional field (address, interrupt #, etc.)
    bool has_metadata;        ///< Whether metadata is populated
    
    BufferedEvent(uint64_t ns_, uint64_t pc_, uint32_t core_id_,
                  const std::string& event_name_, const std::string& source_)
        : ns(ns_), pc(pc_), core_id(core_id_), event_name(event_name_),
          source_name(source_), metadata(0), has_metadata(false) {}
};

/**
 * @brief Perfetto trace buffer with high-water mark flushing
 */
class PerfettoTraceBuffer {
public:
    /**
     * @brief Constructor
     * @param buffer_size Maximum size of in-memory buffer in bytes
     * @param high_water_mark_percent Percentage (0-100) at which to flush
     * @param output_file Path to output .pftrace file
     */
    PerfettoTraceBuffer(size_t buffer_size, unsigned int high_water_mark_percent,
                       const std::string& output_file);
    
    /**
     * @brief Destructor - flushes remaining data
     */
    ~PerfettoTraceBuffer();
    
    /**
     * @brief Write trace data to buffer
     * @param data Pointer to data to write
     * @param size Number of bytes to write
     * @return true if write successful, false if buffer overflow
     */
    bool Write(const void* data, size_t size);
    
    /**
     * @brief Flush buffer to disk
     * @return true if flush successful, false otherwise
     */
    bool Flush();
    
    /**
     * @brief Get current buffer usage percentage
     * @return Usage percentage (0-100)
     */
    unsigned int GetUsagePercent() const;
    
    /**
     * @brief Check if buffer has reached high-water mark
     * @return true if usage >= high_water_mark_percent
     */
    bool IsHighWaterMarkReached() const;
    
    /**
     * @brief Get last error message
     * @return Error message
     */
    const std::string& GetLastError() const;

private:
    std::vector<uint8_t> buffer_;           ///< In-memory buffer
    size_t current_pos_;                    ///< Current write position
    size_t buffer_size_;                    ///< Total buffer size
    unsigned int high_water_mark_percent_;  ///< High-water mark threshold
    std::string output_file_;               ///< Output file path
    std::string last_error_;                ///< Last error message
    
    /**
     * @brief Write buffer contents to file
     * @return true if successful
     */
    bool WriteToFile();
};

/**
 * @brief MTI Perfetto plugin for tracing
 */
class MTIPerfettoPlugin {
public:
    /**
     * @brief Constructor
     */
    MTIPerfettoPlugin();
    
    /**
     * @brief Destructor
     */
    ~MTIPerfettoPlugin();
    
    /**
     * @brief Register simulation with plugin
     * @param sti SystemTraceInterface from simulation
     * @param config_file Path to trace source configuration JSON
     * @param output_file Path to output .pftrace file
     * @return true if registration successful
     */
    bool RegisterSimulation(MTI::SystemTraceInterface* sti,
                           const std::string& config_file,
                           const std::string& output_file);
    
    /**
     * @brief Get configuration manager
     * @return Reference to configuration manager
     */
    TraceSourceConfigManager& GetConfigManager();
    
    /**
     * @brief Get trace buffer
     * @return Pointer to trace buffer
     */
    PerfettoTraceBuffer* GetTraceBuffer();
    
    /**
     * @brief Get last error message
     * @return Error message
     */
    const std::string& GetLastError() const;
    
    /**
     * @brief Finalize plugin and flush all data
     * @return true if finalization successful
     */
    bool Finalize();

    /**
     * @brief Buffer an event for later emission to Perfetto
     *
     * Called from MTI callbacks during simulation. Stores event in in-memory
     * buffer to be emitted later (after simulation ends). This avoids
     * Perfetto initialization overhead during simulation hot path.
     *
     * @param cycle Simulation cycle from MTI::EventRecord
     * @param pc Program counter or primary field value
     * @param core_id Core identifier
     * @param event_name Event type ("Instruction", "Memory", "Interrupt", etc.)
     * @param source_name Trace source name ("INST", "MEMACCESS", etc.)
     */
    void BufferEvent(uint64_t cycle, uint64_t pc, uint32_t core_id,
                    const std::string& event_name,
                    const std::string& source_name);

    /**
     * @brief Emit all buffered events to Perfetto
     *
     * Called from Finalize() after simulation completes.
     * Converts cycles to nanoseconds, sorts by timestamp, and emits via
     * Perfetto SDK TRACE_EVENT macros.
     *
     * @return true if emission successful
     */
    bool EmitBufferedEvents();
    
    /**
     * @brief Flush current buffered events to Perfetto and write to disk
     *
     * Periodically called during simulation when event buffer reaches threshold.
     * Emits events, writes data to trace buffer (with auto-flush), clears buffer.
     * Implements streaming writes with high-water mark flushing.
     *
     * @return true if flush successful
     */
    bool FlushBufferToDisk();

    /**
     * @brief Get buffered event count
     * @return Number of events in buffer
     */
    size_t GetBufferedEventCount() const;

    /**
     * @brief Get track manager
     * @return Reference to track manager
     */
    MTIPerfettoTrackManager& GetTrackManager();

    /**
     * @brief Set timebase configuration for cycle→ns conversion
     * @param config TimebaseConfig for this plugin instance
     */
    void SetTimebaseConfig(const TimebaseConfig& config);

private:
    TraceSourceConfigManager config_mgr_;           ///< Configuration manager
    std::unique_ptr<PerfettoTraceBuffer> trace_buf_; ///< Trace buffer
    std::string last_error_;                        ///< Last error message
    MTI::SystemTraceInterface* sti_;                ///< System trace interface
    
    // Map of (component, source) pair to trace source for callback dispatch
    std::map<std::pair<std::string, std::string>, TraceSourceSpec> configured_sources_;
    
    // Phase 2: Event buffering from callbacks
    std::vector<BufferedEvent> event_buffer_;       ///< Buffered events during simulation
    std::mutex buffer_mutex_;                        ///< Synchronization for buffer access
    TimebaseConfig timebase_config_;                ///< Cycle→nanosecond conversion
    MTIPerfettoTrackManager track_manager_;         ///< Track UUID and name management
    
    // Phase 2b: Perfetto SDK integration
    std::unique_ptr<perfetto::TracingSession> tracing_session_;  ///< Perfetto tracing session
    std::string output_trace_file_;                  ///< Output .pftrace file path
    
    /**
     * @brief Scan all available trace sources and register callbacks
     * @return true if registration successful
     */
    bool ScanAndRegisterTraceSources();
    
    /**
     * @brief Register a single trace source for callbacks
     * @param component Component name
     * @param source Trace source
     * @param spec Trace source specification
     * @return true if registration successful
     */
    bool RegisterTraceSource(const std::string& component,
                            MTI::TraceSource* source,
                            const TraceSourceSpec& spec);

    /**
     * @brief Initialize Perfetto SDK (called once)
     * @return true if initialization successful
     */
    bool InitializePerfetto();

    /**
     * @brief Create all track descriptors in Perfetto
     * @return true if successful
     */
    bool CreateTrackDescriptors();

    /**
     * @brief Write output trace file
     * @return true if write successful
     */
    bool WriteTraceFile();
};

#endif // MTI_PERFETTO_PLUGIN_H
