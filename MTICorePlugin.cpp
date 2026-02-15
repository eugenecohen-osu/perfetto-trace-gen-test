/*!
 *  \file   MTICorePlugin.cpp
 *  \brief  Core plugin implementation
 *  \date   February 2026
 */

#include "MTICorePlugin.h"
#include <cstdio>

bool MTICorePlugin::RegisterSimulation(MTI::SystemTraceInterface* sti,
                                      const std::string& config_file,
                                      const std::string& output_file) {
    // Load configuration
    if (!config_mgr_.LoadConfig(config_file)) {
        last_error_ = "Failed to load config: " + config_mgr_.GetLastError();
        fprintf(stderr, "[MTICorePlugin] %s\n", last_error_.c_str());
        return false;
    }
    
    // Register with main plugin (which manages buffer)
    if (!plugin_.RegisterSimulation(sti, config_file, output_file)) {
        last_error_ = plugin_.GetLastError();
        fprintf(stderr, "[MTICorePlugin] %s\n", last_error_.c_str());
        return false;
    }
    
    return true;
}
