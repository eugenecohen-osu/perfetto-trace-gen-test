#include "MTIPerfettoPlugin.h"

// Forward declarations for MTI/plugin interfaces
// In actual implementation, these would come from ARM Fast Models SDK
namespace eslapi {
    class CAInterface;
}

namespace MTI {
    class SystemTraceInterface;
}

/**
 * @brief Global instance of the MTI Perfetto plugin
 */
static MTIPerfettoPlugin* g_plugin_instance = nullptr;

/**
 * @brief Plugin entry point following ARM Fast Models plugin interface
 * 
 * This function is called by the Fast Models runtime to retrieve the plugin's
 * interface. The plugin is loaded via command-line argument:
 *   - fm_model --plugin libMTIPerfettoPlugin.so
 * Or via environment variable:
 *   - FM_PLUGINS=libMTIPerfettoPlugin.so
 */
extern "C" {
    /**
     * @brief Get the plugin interface
     * @return Pointer to CAInterface for plugin registration
     */
    eslapi::CAInterface* GetCAInterface() {
        // This function should return a pointer to an instance of a class
        // that implements the CAInterface. The actual implementation depends
        // on the ARM Fast Models SDK version being used.
        //
        // For reference, the pattern from ARM examples (SimpleTrace):
        // - Create a PluginFactory instance
        // - Implement virtual methods to create plugin objects
        // - Return the factory's CAInterface
        //
        // This would be filled in with specific MTI SDK calls
        
        fprintf(stderr, "[MTIPerfettoPlugin] GetCAInterface() called (plugin entry point)\n");
        return nullptr; // Placeholder for actual implementation
    }
    
    /**
     * @brief Register the simulation callback
     * 
     * This function is called during simulation setup phase. It receives the
     * SystemTraceInterface (STI) which provides access to trace sources.
     */
    int OnSimulationRegistered(MTI::SystemTraceInterface* sti,
                               const char* config_file,
                               const char* output_file) {
        if (!sti) {
            fprintf(stderr, "ERROR: SystemTraceInterface is null\n");
            return -1;
        }
        
        if (!config_file || !output_file) {
            fprintf(stderr, "ERROR: config_file or output_file is null\n");
            return -1;
        }
        
        // Create plugin instance if not already created
        if (!g_plugin_instance) {
            g_plugin_instance = new MTIPerfettoPlugin();
        }
        
        // Register the simulation
        if (!g_plugin_instance->RegisterSimulation(sti, config_file, output_file)) {
            fprintf(stderr, "ERROR: Failed to register simulation: %s\n",
                   g_plugin_instance->GetLastError().c_str());
            return -1;
        }
        
        fprintf(stderr, "[MTIPerfettoPlugin] Simulation registration successful\n");
        return 0;
    }
    
    /**
     * @brief Finalize the plugin
     * 
     * Called at end of simulation to flush remaining trace data and cleanup
     */
    int OnSimulationFinalize() {
        if (!g_plugin_instance) {
            return 0; // Nothing to finalize
        }
        
        fprintf(stderr, "[MTIPerfettoPlugin] Finalizing plugin...\n");
        
        if (!g_plugin_instance->Finalize()) {
            fprintf(stderr, "ERROR: Failed to finalize plugin: %s\n",
                   g_plugin_instance->GetLastError().c_str());
            delete g_plugin_instance;
            g_plugin_instance = nullptr;
            return -1;
        }
        
        delete g_plugin_instance;
        g_plugin_instance = nullptr;
        
        fprintf(stderr, "[MTIPerfettoPlugin] Plugin finalized successfully\n");
        return 0;
    }
}

/**
 * @brief Utility function to get the plugin instance
 * @return Pointer to plugin instance
 */
MTIPerfettoPlugin* GetPluginInstance() {
    return g_plugin_instance;
}
