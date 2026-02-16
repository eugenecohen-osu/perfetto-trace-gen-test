/*!
 *  \file   MTICorePlugin.h
 *  \brief  Core plugin interface for MTI-Perfetto integration
 *  \date   February 2026
 */

#ifndef MTI_CORE_PLUGIN_H
#define MTI_CORE_PLUGIN_H

#include "MTIPerfettoPlugin.h"
#include "TraceSourceConfig.h"
#include <string>

// Forward declarations for MTI types
namespace MTI {
class SystemTraceInterface;
}

/**
 * @brief Core plugin logic - wraps MTIPerfettoPlugin and configuration
 */
class MTICorePlugin {
public:
    /**
     * @brief Initialize with STI and configuration
     */
    bool RegisterSimulation(MTI::SystemTraceInterface* sti,
                           const std::string& config_file,
                           const std::string& output_file);
    
    /**
     * @brief Get configuration manager
     */
    TraceSourceConfigManager& GetConfigManager() {
        return config_mgr_;
    }
    
    /**
     * @brief Get trace buffer
     */
    PerfettoTraceBuffer* GetTraceBuffer() {
        return plugin_.GetTraceBuffer();
    }
    
    /**
     * @brief Get last error message
     */
    const std::string& GetLastError() const {
        return last_error_;
    }
    
    /**
     * @brief Buffer an event for deferred emission to Perfetto
     * @param cycle Simulation cycle count
     * @param pc Program counter value
     * @param core_id Core/component ID
     * @param event_name Human readable event name
     * @param source_name Trace source name (e.g., "INST", "MEMACCESS")
     */
    void BufferEvent(uint64_t cycle, uint64_t pc, uint32_t core_id,
                     const std::string& event_name, const std::string& source_name) {
        plugin_.BufferEvent(cycle, pc, core_id, event_name, source_name);
    }
    
    /**
     * @brief Shutdown and flush buffers
     */
    bool Finalize() {
        return plugin_.Finalize();
    }

private:
    MTIPerfettoPlugin plugin_;
    TraceSourceConfigManager config_mgr_;
    std::string last_error_;
};

#endif // MTI_CORE_PLUGIN_H
