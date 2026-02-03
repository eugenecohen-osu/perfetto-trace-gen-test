# Fast Models to Perfetto Trace Plugin - Quick Start Guide

## Overview

This guide provides step-by-step instructions to build a Fast Models MTI plugin that generates Perfetto-compatible traces viewable in the Perfetto UI.

## Prerequisites

- ARM Fast Models 11.30+ installed
- Perfetto SDK (amalgamated header available: `perfetto/sdk/perfetto.h`)
- C++17 compiler
- CMake 3.13+

## Quick Architecture

```
Fast Models Simulation
    ↓ (MTI EventRecord callbacks)
FastModelsPerfettoPlugin
    ↓ (Convert to TracePacket protos)
Perfetto TraceWriter
    ↓ (Binary protocol buffer format)
.pftrace file
    ↓ (Open in ui.perfetto.dev)
Timeline visualization
```

## Phase 1: Minimal Implementation

### Step 1: Create Plugin Structure

```bash
mkdir -p FastModelsPerfettoPlugin/src
mkdir -p FastModelsPerfettoPlugin/include
```

### Step 2: Create Header File

**File:** `FastModelsPerfettoPlugin/include/FastModelsPerfettoPlugin.h`

```cpp
#pragma once

#include "MTI/PluginInterface.h"
#include "MTI/PluginFactory.h"
#include "MTI/PluginInstance.h"
#include "MTI/ModelTraceInterface.h"
#include "eslapi/CAInterfaceRegistry.h"

// Forward declare Perfetto types
namespace perfetto {
class TracingSession;
}

class FastModelsPerfettoPlugin : public MTI::PluginInstance {
 public:
  virtual eslapi::CAInterface* ObtainInterface(
      eslapi::if_name_t ifName,
      eslapi::if_rev_t minRev,
      eslapi::if_rev_t* actualRev);

  FastModelsPerfettoPlugin(const char* instance_name,
                           uint32_t num_parameters,
                           eslapi::CADIParameterValue_t* parameter_values);

  virtual eslapi::CADIReturn_t RegisterSimulation(
      eslapi::CAInterface* simulation);

  virtual void Release();
  virtual const char* GetName() const;

 private:
  std::string instance_name_;
  std::unique_ptr<perfetto::TracingSession> tracing_session_;
  
  MTI::EventClass* inst_event_class_ = nullptr;
  MTI::ValueIndex pc_value_index_ = -1;
  
  eslapi::CAInterfaceRegistry interface_registry_;

  // Callback functions
  static void OnInstruction(void* user_data,
                           const MTI::EventClass* event_class,
                           const struct MTI::EventRecord* record);
  
  void HandleInstruction(const MTI::EventClass* event_class,
                        const struct MTI::EventRecord* record);
};

class FastModelsPerfettoPluginFactory : public MTI::PluginFactory {
 public:
  FastModelsPerfettoPluginFactory() : interface_registry_("FM_Perfetto_Factory") {
    interface_registry_.Register<MTI::PluginFactory>(this);
  }

  virtual eslapi::CAInterface* ObtainInterface(
      eslapi::if_name_t ifName,
      eslapi::if_rev_t minRev,
      eslapi::if_rev_t* actualRev);

  virtual uint32_t GetNumberOfParameters();
  virtual eslapi::CADIReturn_t GetParameterInfos(
      eslapi::CADIParameterInfo_t* parameter_info_list);

  virtual eslapi::CAInterface* Instantiate(
      const char* instance_name,
      uint32_t number_of_parameters,
      eslapi::CADIParameterValue_t* parameter_values);

  virtual void Release();

  virtual const char* GetType() const { return "FastModelsPerfetto"; }
  virtual const char* GetVersion() const { return "1.0"; }

 private:
  eslapi::CAInterfaceRegistry interface_registry_;
};
```

### Step 3: Implement Plugin

**File:** `FastModelsPerfettoPlugin/src/FastModelsPerfettoPlugin.cpp`

```cpp
#include "FastModelsPerfettoPlugin.h"
#include "perfetto.h"

#include <cstdio>
#include <fstream>
#include <chrono>

static FastModelsPerfettoPluginFactory* g_plugin_factory = nullptr;

extern "C" {
PLUGIN_INTERFACE_WEXP eslapi::CAInterface* GetCAInterface() {
  if (!g_plugin_factory) {
    g_plugin_factory = new FastModelsPerfettoPluginFactory();
  }
  return g_plugin_factory->ObtainInterface(
      MTI::PluginFactory::GetInterfaceIdentifier(), 1, nullptr);
}
}

// ============================================================================
// FastModelsPerfettoPlugin Implementation
// ============================================================================

FastModelsPerfettoPlugin::FastModelsPerfettoPlugin(
    const char* instance_name,
    uint32_t num_parameters,
    eslapi::CADIParameterValue_t* parameter_values)
    : instance_name_(instance_name),
      interface_registry_("FastModelsPerfettoPlugin") {
  interface_registry_.Register<MTI::PluginInstance>(this);
}

eslapi::CAInterface* FastModelsPerfettoPlugin::ObtainInterface(
    eslapi::if_name_t ifName,
    eslapi::if_rev_t minRev,
    eslapi::if_rev_t* actualRev) {
  return interface_registry_.ObtainInterface(ifName, minRev, actualRev);
}

eslapi::CADIReturn_t FastModelsPerfettoPlugin::RegisterSimulation(
    eslapi::CAInterface* ca_interface) {
  if (!ca_interface) {
    fprintf(stderr, "Error: Null simulation interface\n");
    return eslapi::CADI_STATUS_IllegalArgument;
  }

  // Initialize Perfetto
  perfetto::TracingInitArgs args;
  args.backends = perfetto::kInProcessBackend;
  perfetto::Tracing::Initialize(args);
  perfetto::TrackEvent::Register();

  // Start tracing session
  perfetto::TraceConfig cfg;
  cfg.add_buffers()->set_size_kb(8192);  // 8MB buffer
  auto* ds_cfg = cfg.add_data_sources()->mutable_config();
  ds_cfg->set_name("track_event");
  
  tracing_session_ = perfetto::Tracing::NewTrace();
  tracing_session_->Setup(cfg);
  tracing_session_->StartBlocking();

  // Get SystemTraceInterface
  MTI::SystemTraceInterface* sti =
      ca_interface->ObtainPointer<MTI::SystemTraceInterface>();
  if (!sti) {
    fprintf(stderr, "Error: No SystemTraceInterface\n");
    return eslapi::CADI_STATUS_IllegalArgument;
  }

  // Iterate through trace components
  uint32_t num_components = sti->GetNumOfTraceComponents();
  printf("Found %u trace components\n", num_components);

  for (uint32_t i = 0; i < num_components; ++i) {
    eslapi::CAInterface* comp_interface = sti->GetComponentTrace(i);
    MTI::ComponentTraceInterface* cti =
        comp_interface->ObtainPointer<MTI::ComponentTraceInterface>();

    if (!cti) continue;

    MTI::TraceSource* inst_source = cti->GetTraceSource("INST");
    if (!inst_source) {
      printf("Component %u: No INST trace source\n", i);
      continue;
    }

    printf("Component %u: Attaching to INST trace source\n", i);

    // Get PC field
    const MTI::EventFieldType* pc_field = inst_source->GetField("PC");
    if (!pc_field) {
      fprintf(stderr, "Error: No PC field in INST source\n");
      return eslapi::CADI_STATUS_GeneralError;
    }

    // Create event class with PC field
    MTI::FieldMask mask = 1 << pc_field->GetIndex();
    inst_event_class_ = inst_source->CreateEventClass(mask);

    if (!inst_event_class_) {
      fprintf(stderr, "Error: Failed to create EventClass\n");
      return eslapi::CADI_STATUS_GeneralError;
    }

    // Get PC value index
    pc_value_index_ = inst_event_class_->GetValueIndex("PC");
    if (pc_value_index_ == -1) {
      fprintf(stderr, "Error: Failed to get PC value index\n");
      return eslapi::CADI_STATUS_GeneralError;
    }

    // Register callback
    MTI::Status status = inst_event_class_->RegisterCallback(
        OnInstruction, this);

    if (status != MTI::MTI_OK) {
      fprintf(stderr, "Error: Failed to register callback\n");
      return eslapi::CADI_STATUS_GeneralError;
    }

    break;  // For now, use first component with INST
  }

  return eslapi::CADI_STATUS_OK;
}

void FastModelsPerfettoPlugin::Release() {
  if (tracing_session_) {
    perfetto::TrackEvent::Flush();
    tracing_session_->StopBlocking();
    
    std::vector<char> trace_data = tracing_session_->ReadTraceBlocking();
    
    // Write to file
    std::ofstream output("fast_models_trace.pftrace",
                        std::ios::out | std::ios::binary);
    output.write(&trace_data[0], std::streamsize(trace_data.size()));
    output.close();
    
    printf("Trace written to fast_models_trace.pftrace (%zu bytes)\n",
           trace_data.size());
  }
  
  delete this;
}

const char* FastModelsPerfettoPlugin::GetName() const {
  return instance_name_.c_str();
}

void FastModelsPerfettoPlugin::OnInstruction(
    void* user_data,
    const MTI::EventClass* event_class,
    const struct MTI::EventRecord* record) {
  FastModelsPerfettoPlugin* self =
      reinterpret_cast<FastModelsPerfettoPlugin*>(user_data);
  self->HandleInstruction(event_class, record);
}

void FastModelsPerfettoPlugin::HandleInstruction(
    const MTI::EventClass* event_class,
    const struct MTI::EventRecord* record) {
  uint64_t pc = record->Get<uint64_t>(event_class, pc_value_index_);
  
  // Emit Perfetto event
  TRACE_EVENT_INSTANT("arm.fastmodels", "Instruction",
                     perfetto::TerminalColor::kGreen,
                     "pc", static_cast<void*>(reinterpret_cast<void*>(pc)));
}

// ============================================================================
// FastModelsPerfettoPluginFactory Implementation
// ============================================================================

eslapi::CAInterface* FastModelsPerfettoPluginFactory::ObtainInterface(
    eslapi::if_name_t ifName,
    eslapi::if_rev_t minRev,
    eslapi::if_rev_t* actualRev) {
  return interface_registry_.ObtainInterface(ifName, minRev, actualRev);
}

uint32_t FastModelsPerfettoPluginFactory::GetNumberOfParameters() {
  return 0;
}

eslapi::CADIReturn_t FastModelsPerfettoPluginFactory::GetParameterInfos(
    eslapi::CADIParameterInfo_t* parameter_info_list) {
  return eslapi::CADI_STATUS_OK;
}

eslapi::CAInterface* FastModelsPerfettoPluginFactory::Instantiate(
    const char* instance_name,
    uint32_t number_of_parameters,
    eslapi::CADIParameterValue_t* parameter_values) {
  return new FastModelsPerfettoPlugin(instance_name, number_of_parameters,
                                     parameter_values)
      ->ObtainInterface(MTI::PluginInstance::GetInterfaceIdentifier(), 0,
                       nullptr);
}

void FastModelsPerfettoPluginFactory::Release() {
  // Plugin factory is kept alive for the duration of the simulation
}
```

### Step 4: CMakeLists.txt

**File:** `FastModelsPerfettoPlugin/CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.13)
project(FastModelsPerfettoPlugin)

set(CMAKE_CXX_STANDARD 17)

# Fast Models paths - adjust based on your installation
set(FM_INSTALL_DIR $ENV{FM_INSTALL_DIR})
if(NOT FM_INSTALL_DIR)
  set(FM_INSTALL_DIR "/opt/ARM/FastModelsPortfolio_11.30")
endif()

# Perfetto SDK path
set(PERFETTO_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../perfetto/sdk")

# Create plugin library
add_library(FastModelsPerfettoPlugin SHARED
  src/FastModelsPerfettoPlugin.cpp
)

target_include_directories(FastModelsPerfettoPlugin PRIVATE
  include
  ${FM_INSTALL_DIR}/include
  ${PERFETTO_SDK_DIR}
)

# Link against FM runtime library if available
if(EXISTS "${FM_INSTALL_DIR}/lib/Linux64_armv8l_GCC-12.3")
  target_link_directories(FastModelsPerfettoPlugin PRIVATE
    ${FM_INSTALL_DIR}/lib/Linux64_armv8l_GCC-12.3
  )
  target_link_libraries(FastModelsPerfettoPlugin PRIVATE
    fmruntime
  )
endif()

# Platform-specific settings
if(UNIX AND NOT APPLE)
  target_link_libraries(FastModelsPerfettoPlugin PRIVATE
    pthread
    dl
  )
elseif(WIN32)
  # Windows-specific linking if needed
endif()

# Set output directory
set_target_properties(FastModelsPerfettoPlugin PROPERTIES
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
)
```

### Step 5: Build

```bash
cd FastModelsPerfettoPlugin
mkdir build && cd build
cmake ..
cmake --build . --config Release
```

### Step 6: Run with Fast Models

```bash
# Source FM environment
source /opt/ARM/FastModelsPortfolio_11.30/etc/setup.sh

# Run model with plugin
./some_fast_models_executable \
  --plugin ./lib/libFastModelsPerfettoPlugin.so

# Check output
ls -lh fast_models_trace.pftrace
```

## Visualizing Traces

### Option 1: Online (Recommended)
1. Navigate to https://ui.perfetto.dev
2. Click "Open trace file"
3. Select `fast_models_trace.pftrace`
4. Explore timeline

### Option 2: Text Conversion
```bash
# Use Perfetto tools to convert to human-readable format
./perfetto/tools/traceconv text fast_models_trace.pftrace > trace.txt
cat trace.txt
```

### Option 3: Query with SQL
```bash
# Use trace processor
./perfetto/tools/trace_processor_shell fast_models_trace.pftrace
> SELECT COUNT(*) FROM track_event WHERE name = 'Instruction';
```

## Next Steps

### Phase 2: Multi-Source Support
- Add memory trace events
- Include register value annotations
- Support for multiple cores with per-core tracks

### Phase 3: Performance
- Implement event batching
- Use proto interning for string deduplication
- Ring buffer implementation for large traces

### Phase 4: Integration
- Parse Fast Models cycle counters
- Map to absolute timestamps
- Support multiple clock domains

## Troubleshooting

### Plugin Not Loading
```bash
# Check for undefined symbols
ldd ./lib/libFastModelsPerfettoPlugin.so

# Add FM include path to CMakeLists.txt if needed
target_include_directories(...
  ${FM_INSTALL_DIR}/include/fmruntime
)
```

### Empty Trace File
- Verify model actually executes instructions
- Check that RegisterSimulation is called
- Add debug printf statements in callbacks

### Perfetto Build Issues
- Download full perfetto source if SDK header isn't sufficient
- Use amalgamated header: `perfetto/sdk/perfetto.h`

## References

- Fast Models MTI: [FAST_MODELS_PERFETTO_INTEGRATION.md](../FAST_MODELS_PERFETTO_INTEGRATION.md)
- Perfetto Docs: https://perfetto.dev/docs
- Perfetto UI: https://ui.perfetto.dev
