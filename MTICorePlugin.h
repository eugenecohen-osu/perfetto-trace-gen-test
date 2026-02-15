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
