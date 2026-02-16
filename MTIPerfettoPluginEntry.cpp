#include "MTIPerfettoPlugin.h"
#include "MTI/PluginInterface.h"
#include "MTI/PluginFactory.h"
#include "MTI/PluginInstance.h"
#include "MTI/ModelTraceInterface.h"
#include "eslapi/CAInterfaceRegistry.h"
#include <cstdio>
#include <cstring>

/**
 * @brief MTI Perfetto Plugin Instance implementation
 * 
 * Integrates with ARM Fast Models' MTI system following the PluginInstance pattern.
 * Registers callbacks for configured trace sources and writes events to Perfetto format.
 */
class MTIPerfettoPluginImpl : public MTI::PluginInstance {
public:
    MTIPerfettoPluginImpl(const char* instance_name, uint32_t num_params,
                        eslapi::CADIParameterValue_t* param_values);
    
    virtual eslapi::CAInterface* ObtainInterface(eslapi::if_name_t ifName,
                                                eslapi::if_rev_t minRev,
                                                eslapi::if_rev_t* actualRev);
    
    virtual eslapi::CADIReturn_t RegisterSimulation(eslapi::CAInterface* simulation);
    
    virtual void Release();
    
    virtual const char* GetName() const { return instance_name_.c_str(); }

private:
    std::string instance_name_;
    MTIPerfettoPlugin core_plugin_;
    eslapi::CAInterfaceRegistry interface_registry_;
    
    // Callback for INST events
    static void OnInstEventCallback(void* user_data,
                                   const MTI::EventClass* event_class,
                                   const MTI::EventRecord* record);
    
    void HandleInstEvent(const MTI::EventClass* event_class,
                        const MTI::EventRecord* record);
    
    eslapi::CADIReturn_t Error(const char* message) const;
};

/**
 * @brief MTI Perfetto Plugin Factory implementation
 * 
 * Implements the PluginFactory interface for Fast Models plugin loading system.
 */
class MTIPerfettoPluginFactory : public MTI::PluginFactory {
public:
    MTIPerfettoPluginFactory() : interface_registry_("MTIPerfettoPluginFactory") {
        interface_registry_.Register<MTI::PluginFactory>(this);
    }
    
    virtual eslapi::CAInterface* ObtainInterface(eslapi::if_name_t ifName,
                                                eslapi::if_rev_t minRev,
                                                eslapi::if_rev_t* actualRev) {
        return interface_registry_.ObtainInterface(ifName, minRev, actualRev);
    }
    
    virtual uint32_t GetNumberOfParameters() { return 0; }
    
    virtual eslapi::CADIReturn_t GetParameterInfos(eslapi::CADIParameterInfo_t* info_list) {
        (void)info_list; // Suppress unused warning
        return eslapi::CADI_STATUS_OK;
    }
    
    virtual eslapi::CAInterface* Instantiate(const char* instance_name,
                                            uint32_t num_params,
                                            eslapi::CADIParameterValue_t* param_values) {
        MTIPerfettoPluginImpl* plugin = new MTIPerfettoPluginImpl(instance_name, num_params, param_values);
        return plugin->ObtainInterface(MTI::PluginInstance::IFNAME(),
                                      MTI::PluginInstance::IFREVISION(),
                                      nullptr);
    }
    
    virtual void Release() { delete this; }
    
    virtual const char* GetType() const { return "MTIPerfettoTrace"; }
    virtual const char* GetVersion() const { return "1.0"; }

private:
    eslapi::CAInterfaceRegistry interface_registry_;
};

// Global factory instance
static MTIPerfettoPluginFactory* g_factory = nullptr;

/**
 * @brief Get the plugin factory interface
 * 
 * This is the main entry point called by Fast Models framework.
 * Returns a factory that will create plugin instances.
 */
extern "C" {
    PLUGIN_INTERFACE_WEXP eslapi::CAInterface* GetCAInterface() {
        if (!g_factory) {
            g_factory = new MTIPerfettoPluginFactory();
        }
        eslapi::if_rev_t actual_rev;
        return g_factory->ObtainInterface(MTI::PluginFactory::IFNAME(),
                                         MTI::PluginFactory::IFREVISION(),
                                         &actual_rev);
    }
}

// MTIPerfettoPluginImpl implementation
MTIPerfettoPluginImpl::MTIPerfettoPluginImpl(const char* instance_name,
                                          uint32_t num_params,
                                          eslapi::CADIParameterValue_t* param_values)
    : instance_name_(instance_name),
      interface_registry_(instance_name) {
    
    (void)num_params;     // Suppress unused warnings
    (void)param_values;
    
    interface_registry_.Register<MTI::PluginInstance>(this);
}

eslapi::CAInterface* MTIPerfettoPluginImpl::ObtainInterface(eslapi::if_name_t ifName,
                                                         eslapi::if_rev_t minRev,
                                                         eslapi::if_rev_t* actualRev) {
    return interface_registry_.ObtainInterface(ifName, minRev, actualRev);
}

eslapi::CADIReturn_t MTIPerfettoPluginImpl::Error(const char* message) const {
    fprintf(stderr, "ERROR [%s]: %s\n", instance_name_.c_str(), message);
    return eslapi::CADI_STATUS_GeneralError;
}

eslapi::CADIReturn_t MTIPerfettoPluginImpl::RegisterSimulation(eslapi::CAInterface* ca_interface) {
    if (!ca_interface) {
        return Error("CAInterface pointer is null");
    }
    
    // Get System Trace Interface from the simulation
    MTI::SystemTraceInterface* sti = ca_interface->ObtainPointer<MTI::SystemTraceInterface>();
    if (!sti) {
        return Error("Failed to obtain SystemTraceInterface");
    }
    
    // Initialize core plugin with configuration and buffer
    if (!core_plugin_.RegisterSimulation(sti, "trace_sources_config.json", "perfetto_trace.pftrace")) {
        return Error(core_plugin_.GetLastError().c_str());
    }
    
    // Get the configuration manager to find our target trace sources
    auto& config_mgr = core_plugin_.GetConfigManager();
    
    // Iterate through all components and trace sources
    MTI::SystemTraceInterface::TraceComponentIndex num_components = sti->GetNumOfTraceComponents();
    fprintf(stderr, "[MTIPerfettoTrace] Found %d trace components\n", num_components);
    
    for (MTI::SystemTraceInterface::TraceComponentIndex comp_idx = 0; comp_idx < num_components; ++comp_idx) {
        eslapi::CAInterface* comp_ca_if = sti->GetComponentTrace(comp_idx);
        if (!comp_ca_if) {
            continue;
        }
        
        MTI::ComponentTraceInterface* cti = comp_ca_if->ObtainPointer<MTI::ComponentTraceInterface>();
        if (!cti) {
            continue;
        }
        
        std::string component_path = sti->GetComponentTracePath(comp_idx);
        //fprintf(stderr, "[MTIPerfettoTrace] Scanning component: %s\n", component_path.c_str());
        
        // Get the INST trace source (our target for initial implementation)
        MTI::TraceSource* inst_source = cti->GetTraceSource("INST");
        if (!inst_source) {
            //fprintf(stderr, "[MTIPerfettoTrace] No INST source in %s\n", component_path.c_str());
            continue;
        }
        
        // Check if this component matches our configuration
        auto matches = config_mgr.FindMatches(component_path, "INST");
        if (matches.empty()) {
            //fprintf(stderr, "[MTIPerfettoTrace] INST source not configured for %s\n", component_path.c_str());
            continue;
        }
        
        fprintf(stderr, "[MTIPerfettoTrace] Registering INST source for %s\n", component_path.c_str());
        
        // Create field mask for PC field (instruction address)
        const MTI::EventFieldType* pc_field = inst_source->GetField("PC");
        if (!pc_field) {
            fprintf(stderr, "[MTIPerfettoTrace] Warning: No PC field in INST source\n");
            continue;
        }
        
        MTI::FieldMask field_mask = 1 << pc_field->GetIndex();
        
        // Create event class with the field mask
        MTI::EventClass* event_class = inst_source->CreateEventClass(field_mask);
        if (!event_class) {
            return Error("Failed to create EventClass for INST source");
        }
        
        // Register our callback
        MTI::Status status = event_class->RegisterCallback(OnInstEventCallback, this);
        if (status != MTI::MTI_OK) {
            return Error("Failed to register callback for INST source");
        }
        
        fprintf(stderr, "[MTIPerfettoTrace] Successfully registered INST callback for %s\n", 
               component_path.c_str());
    }
    
    fprintf(stderr, "[MTIPerfettoTrace] RegisterSimulation complete\n");
    return eslapi::CADI_STATUS_OK;
}

void MTIPerfettoPluginImpl::Release() {
    // Finalize the core plugin to flush any remaining data
    core_plugin_.Finalize();
    delete this;
}

void MTIPerfettoPluginImpl::OnInstEventCallback(void* user_data,
                                             const MTI::EventClass* event_class,
                                             const MTI::EventRecord* record) {
    if (!user_data || !event_class || !record) {
        return;
    }
    
    MTIPerfettoPluginImpl* self = static_cast<MTIPerfettoPluginImpl*>(user_data);
    self->HandleInstEvent(event_class, record);
}

void MTIPerfettoPluginImpl::HandleInstEvent(const MTI::EventClass* event_class,
                                          const MTI::EventRecord* record) {
    if (!event_class || !record) {
        return;
    }
    
    MTI::ValueIndex pc_index = event_class->GetValueIndex("PC");
    if (pc_index < 0) return;

    uint64_t pc = 0;
    try {
        pc = record->Get<uint64_t>(event_class, pc_index);
    } catch (...) {
        return;
    }

    // TODO: Get real cycle from MTI record. Placeholder for now.
    static uint64_t cycle_counter = 0;
    uint64_t ns = cycle_counter++;  // At 1 GHz, cycle == ns

    // Emit directly to Perfetto (no intermediate buffer)
    core_plugin_.EmitInstEvent(ns, pc, 0 /*core_id*/);
}
