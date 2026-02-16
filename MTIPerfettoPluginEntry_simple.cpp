/*!
 *  \file   MTIPerfettoPluginEntry_simple.cpp
 *  \brief  Simple MTI Perfetto plugin - based on ARM SimpleTrace example
 *  \date   February 2026
 */

// MTI headers MUST come first to provide full type definitions
// ModelTraceInterface MUST be before PluginInterface (which includes CAInterface with templates)
#include "MTI/ModelTraceInterface.h"
#include "MTI/PluginInterface.h"
#include "MTI/PluginFactory.h"
#include "MTI/PluginInstance.h"
#include "eslapi/CAInterfaceRegistry.h"

// Now include our plugin headers (which have forward declarations of MTI types)
#include "MTICorePlugin.h"
#include <cstdio>
#include <cstdlib>
#include <string>

/**
 * @brief MTI Perfetto plugin implementation based on SimpleTrace pattern
 */
class MTIPerfettoTracePlugin :
    public MTI::PluginInstance
{
public:
    virtual eslapi::CAInterface * ObtainInterface(eslapi::if_name_t    ifName,
                                                  eslapi::if_rev_t     minRev,
                                                  eslapi::if_rev_t *   actualRev);

    MTIPerfettoTracePlugin(const char *instance_name,
                          uint32_t num_parameters,
                          eslapi::CADIParameterValue_t *parameter_values);

    /** Associate plugin with simulation instance. */
    virtual eslapi::CADIReturn_t RegisterSimulation(eslapi::CAInterface *simulation);

    // Cleanup before unload
    virtual void Release();

    virtual const char *GetName() const;

public: // Callback for INST events
    static void OnInstEvent_Thunk(void * user_data,
                                 const MTI::EventClass *event_class,
                                 const MTI::EventRecord *record);

    eslapi::CADIReturn_t Error(const char *message) const;

private:
    std::string instance_name_;
    MTICorePlugin core_plugin_;
    MTI::EventClass *inst_event_class_;
    MTI::ValueIndex inst_pc_index_;
    uint32_t current_component_id_;  // Track which component is registering callbacks
    eslapi::CAInterfaceRegistry interface_registry_;

    void OnInstEvent(const MTI::EventClass *event_class,
                    const MTI::EventRecord *record);
    
    void DumpAvailableTraceSources(MTI::SystemTraceInterface *sti);
};

/**
 * @brief MTI Perfetto plugin factory
 */
class MTIPerfettoTracePluginFactory: public MTI::PluginFactory
{
public:
    MTIPerfettoTracePluginFactory() : interface_registry_("MTIPerfettoTracePluginFactory")
    {
        interface_registry_.Register<MTI::PluginFactory>(this);
    }

    virtual eslapi::CAInterface * ObtainInterface(eslapi::if_name_t    ifName,
                                                  eslapi::if_rev_t     minRev,
                                                  eslapi::if_rev_t *   actualRev);

    virtual uint32_t GetNumberOfParameters();

    virtual eslapi::CADIReturn_t GetParameterInfos(eslapi::CADIParameterInfo_t *parameter_info_list);

    virtual eslapi::CAInterface *Instantiate(const char *instance_name,
                                             uint32_t number_of_parameters,
                                             eslapi::CADIParameterValue_t *parameter_values);

    virtual void Release();

    virtual const char *GetType() const { return "MTIPerfettoTrace"; }
    virtual const char *GetVersion() const { return "1.0"; }

private:
    eslapi::CAInterfaceRegistry interface_registry_;
};

// Global factory instance
static MTIPerfettoTracePluginFactory* g_factory = nullptr;

/////////////////////////////////////////////////////////////////////////////
// Plugin entry point
/////////////////////////////////////////////////////////////////////////////

extern "C" {
    PLUGIN_INTERFACE_WEXP eslapi::CAInterface* GetCAInterface()
    {
        fprintf(stderr, "=== [MTIPerfettoPlugin] NEW write_into_file build loaded (v2.0) ===\n");
        if (!g_factory) {
            g_factory = new MTIPerfettoTracePluginFactory();
        }
        
        eslapi::if_rev_t actual_rev;
        return g_factory->ObtainInterface(MTI::PluginFactory::IFNAME(),
                                         MTI::PluginFactory::IFREVISION(),
                                         &actual_rev);
    }
}

/////////////////////////////////////////////////////////////////////////////
// MTIPerfettoTracePlugin implementation
/////////////////////////////////////////////////////////////////////////////

MTIPerfettoTracePlugin::MTIPerfettoTracePlugin(const char *instance_name_,
                                             uint32_t /*number_parameters*/,
                                             eslapi::CADIParameterValue_t * /*parameter_values*/)
    : instance_name_(instance_name_),
      inst_event_class_(nullptr),
      inst_pc_index_(-1),
      current_component_id_(0),
      interface_registry_("MTIPerfettoTracePlugin")
{
    interface_registry_.Register<PluginInstance>(this);
}

eslapi::CAInterface * MTIPerfettoTracePlugin::ObtainInterface(eslapi::if_name_t    ifName,
                                                             eslapi::if_rev_t     minRev,
                                                             eslapi::if_rev_t *   actualRev)
{
    return interface_registry_.ObtainInterface(ifName, minRev, actualRev);
}

eslapi::CADIReturn_t MTIPerfettoTracePlugin::Error(const char *message) const
{
    fprintf(stderr, "Error: Trace plugin %s: %s\n", instance_name_.c_str(), message);
    return eslapi::CADI_STATUS_GeneralError;
}

eslapi::CADIReturn_t MTIPerfettoTracePlugin::RegisterSimulation(eslapi::CAInterface *ca_interface)
{
    if (!ca_interface)
        return eslapi::CADI_STATUS_IllegalArgument;

    // Get the System Trace Interface
    MTI::SystemTraceInterface *sti = ca_interface->ObtainPointer<MTI::SystemTraceInterface>();

    if (!sti)
        return eslapi::CADI_STATUS_IllegalArgument;

    // Check for custom trace config file via environment variable
    const char* config_file = "trace_sources_config.json";
    const char* env_config = std::getenv("MTI_TRACE_CONFIG");
    if (env_config) {
        config_file = env_config;
        fprintf(stderr, "[MTIPerfettoTrace] Using trace config from environment: %s\n", config_file);
    } else {
        fprintf(stderr, "[MTIPerfettoTrace] Using default trace config: %s\n", config_file);
    }

    // Determine output file — prefer MTI_TRACE_OUTPUT env var, fallback to fixed name
    const char* env_output = std::getenv("MTI_TRACE_OUTPUT");
    std::string output_file = env_output ? env_output : "perfetto_trace.pftrace";
    fprintf(stderr, "[MTIPerfettoTrace] Output trace: %s\n", output_file.c_str());

    // Initialize core plugin
    if (!core_plugin_.RegisterSimulation(sti, config_file, output_file)) {
        fprintf(stderr, "[MTIPerfettoTrace] Failed to init core plugin: %s\n",
               core_plugin_.GetLastError().c_str());        return Error("Failed to initialize core plugin");
    }

    // Check if there is at least one component with trace
    MTI::SystemTraceInterface::TraceComponentIndex num_components = sti->GetNumOfTraceComponents();
    if (num_components == 0)
        return Error("No components provide trace.");

    fprintf(stderr, "[MTIPerfettoTrace] Found %d trace components\n", num_components);

    auto& config_mgr = core_plugin_.GetConfigManager();

    // Iterate through components to find configured INST sources
    for (MTI::SystemTraceInterface::TraceComponentIndex idx = 0; idx < num_components; ++idx) {
        eslapi::CAInterface *caif = sti->GetComponentTrace(idx);
        MTI::ComponentTraceInterface *cti = caif->ObtainPointer<MTI::ComponentTraceInterface>();
        
        if (!cti)
            continue;

        std::string comp_path = sti->GetComponentTracePath(idx);
        //fprintf(stderr, "[MTIPerfettoTrace] Scanning component: %s (idx=%d)\n", comp_path.c_str(), idx);

        // Get the INST trace source
        MTI::TraceSource *source = cti->GetTraceSource("INST");
        if (!source) {
            //fprintf(stderr, "[MTIPerfettoTrace] No INST source in %s\n", comp_path.c_str());
            continue;
        }

        // Check configuration
        auto matches = config_mgr.FindMatches(comp_path, "INST");
        if (matches.empty()) {
            //fprintf(stderr, "[MTIPerfettoTrace] INST not in config for %s\n", comp_path.c_str());
            continue;
        }

        fprintf(stderr, "[MTIPerfettoTrace] Registering INST for %s\n", comp_path.c_str());

        // Store component ID for callback use
        current_component_id_ = idx;
        const MTI::EventFieldType *field = source->GetField("PC");
        if (!field)
            return Error("No field named \"PC\" found in \"INST\" trace source.");

        MTI::FieldMask mask = 1 << field->GetIndex();

        // Create event class
        inst_event_class_ = source->CreateEventClass(mask);
        if (!inst_event_class_)
            return Error("Problem when creating EventClass.");

        // Register callback
        MTI::Status status = inst_event_class_->RegisterCallback(OnInstEvent_Thunk, this);
        if (status != MTI::MTI_OK)
            return Error("EventClass::RegisterCallback() returned error.");

        inst_pc_index_ = inst_event_class_->GetValueIndex("PC");
        if (inst_pc_index_ == -1)
            return Error("EventClass::GetValueIndex(\"PC\") returned error.");

        fprintf(stderr, "[MTIPerfettoTrace] Successfully registered INST callback\n");
    }

    // Dump all available trace sources for diagnostic purposes
    fprintf(stderr, "[MTIPerfettoTrace] Dumping available trace sources to trace-sources.txt\n");
    DumpAvailableTraceSources(sti);

    fprintf(stderr, "[MTIPerfettoTrace] RegisterSimulation complete\n");
    return eslapi::CADI_STATUS_OK;
}

void MTIPerfettoTracePlugin::Release()
{
    core_plugin_.Finalize();
    delete this;
}

const char * MTIPerfettoTracePlugin::GetName() const
{
    return instance_name_.c_str();
}

void MTIPerfettoTracePlugin::OnInstEvent(const MTI::EventClass *event_class,
                                        const MTI::EventRecord *record)
{
    if (!event_class || !record)
        return;

    // Extract PC from event record
    uint64_t pc = record->Get<uint64_t>(event_class, inst_pc_index_);
    
    // TODO: Get real cycle count from MTI EventRecord or system timer.
    // For now, use placeholder. Replace with:
    //   uint64_t cycle = record->GetCycleCount(); // or appropriate MTI API
    static uint64_t cycle_counter = 0;
    uint64_t cycle = cycle_counter++;
    
    // Convert cycle to nanoseconds using timebase config
    // Default TimebaseConfig: 1 GHz → 1 ns/cycle
    uint64_t ns = cycle;  // At 1 GHz, cycle == nanosecond
    
    uint32_t core_id = current_component_id_;
    
    // Emit directly to Perfetto (no intermediate buffer)
    core_plugin_.EmitInstEvent(ns, pc, core_id);
}

void MTIPerfettoTracePlugin::OnInstEvent_Thunk(void * user_data,
                                              const MTI::EventClass *event_class,
                                              const MTI::EventRecord *record)
{
    MTIPerfettoTracePlugin *plugin = reinterpret_cast<MTIPerfettoTracePlugin *>(user_data);
    plugin->OnInstEvent(event_class, record);
}

void MTIPerfettoTracePlugin::DumpAvailableTraceSources(MTI::SystemTraceInterface *sti)
{
    FILE *fp = fopen("trace-sources.txt", "w");
    if (!fp) {
        fprintf(stderr, "[MTIPerfettoTrace] Failed to open trace-sources.txt for writing\n");
        return;
    }

    fprintf(fp, "=== Available MTI Trace Sources ===\n");
    fprintf(fp, "Format: path.to.component.TRACE_SOURCE_NAME [fields]\n\n");

    MTI::SystemTraceInterface::TraceComponentIndex num_components = sti->GetNumOfTraceComponents();
    int total_sources = 0;

    for (MTI::SystemTraceInterface::TraceComponentIndex idx = 0; idx < num_components; ++idx) {
        eslapi::CAInterface *caif = sti->GetComponentTrace(idx);
        MTI::ComponentTraceInterface *cti = caif->ObtainPointer<MTI::ComponentTraceInterface>();
        
        if (!cti)
            continue;

        std::string comp_path = sti->GetComponentTracePath(idx);
        int num_sources = cti->GetNumOfTraceSources();
        
        if (num_sources == 0)
            continue;  // Skip components with no trace sources

        // Iterate through all trace sources using index-based GetTraceSource
        for (int src_idx = 0; src_idx < num_sources; ++src_idx) {
            MTI::TraceSource *source = cti->GetTraceSource(src_idx);
            if (source) {
                const char* source_name = source->GetName();
                if (!source_name)
                    source_name = "(unnamed)";
                
                // Build full path: component_path.TRACE_SOURCE_NAME
                std::string full_path = comp_path + "." + source_name;
                
                // Get field information
                int num_fields = source->GetNumFields();
                std::string fields_info = "[";
                for (int f = 0; f < num_fields; ++f) {
                    const MTI::EventFieldType *field = source->GetField(f);
                    if (field) {
                        const char* field_name = field->GetName();
                        if (field_name) {
                            if (f > 0) fields_info += ", ";
                            fields_info += field_name;
                        }
                    }
                }
                fields_info += "]";
                
                // Write single-line format
                fprintf(fp, "%-100s %s\n", full_path.c_str(), fields_info.c_str());
                total_sources++;
            }
        }
    }

    fprintf(fp, "\n=== Total Trace Sources: %d ===\n", total_sources);
    fclose(fp);
    
    fprintf(stderr, "[MTIPerfettoTrace] Dumped %d available trace sources to trace-sources.txt\n", total_sources);
}

/////////////////////////////////////////////////////////////////////////////
// MTIPerfettoTracePluginFactory implementation
/////////////////////////////////////////////////////////////////////////////

eslapi::CAInterface *
MTIPerfettoTracePluginFactory::ObtainInterface(eslapi::if_name_t    ifName,
                                              eslapi::if_rev_t     minRev,
                                              eslapi::if_rev_t *   actualRev)
{
    return interface_registry_.ObtainInterface(ifName, minRev, actualRev);
}

uint32_t
MTIPerfettoTracePluginFactory::GetNumberOfParameters()
{
    return 0;
}

eslapi::CADIReturn_t
MTIPerfettoTracePluginFactory::GetParameterInfos(eslapi::CADIParameterInfo_t* /*parameter_info_list*/)
{
    return eslapi::CADI_STATUS_OK;
}

eslapi::CAInterface *
MTIPerfettoTracePluginFactory::Instantiate(const char *instance_name,
                                          uint32_t number_of_parameters,
                                          eslapi::CADIParameterValue_t *parameter_values)
{
    MTIPerfettoTracePlugin* plugin = new MTIPerfettoTracePlugin(instance_name, 
                                                               number_of_parameters,
                                                               parameter_values);
    return plugin->ObtainInterface(MTI::PluginInstance::IFNAME(),
                                  MTI::PluginInstance::IFREVISION(),
                                  nullptr);
}

void
MTIPerfettoTracePluginFactory::Release()
{
    delete this;
}
