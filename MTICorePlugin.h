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
