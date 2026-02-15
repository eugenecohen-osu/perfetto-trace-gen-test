#ifndef MTI_PERFETTO_PLUGIN_H
#define MTI_PERFETTO_PLUGIN_H

#include "TraceSourceConfig.h"
#include <string>
#include <memory>
#include <map>
#include <vector>
#include <cstdint>

// Forward declarations for MTI types
namespace MTI {
class SystemTraceInterface;
class ComponentTraceInterface;
class TraceSource;
class EventClass;
class EventRecord;
}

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

private:
    TraceSourceConfigManager config_mgr_;           ///< Configuration manager
    std::unique_ptr<PerfettoTraceBuffer> trace_buf_; ///< Trace buffer
    std::string last_error_;                        ///< Last error message
    MTI::SystemTraceInterface* sti_;                ///< System trace interface
    
    // Map of (component, source) pair to trace source for callback dispatch
    std::map<std::pair<std::string, std::string>, TraceSourceSpec> configured_sources_;
    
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
};

#endif // MTI_PERFETTO_PLUGIN_H
