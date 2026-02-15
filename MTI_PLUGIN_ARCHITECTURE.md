# MTI Perfetto Plugin Architecture

## Overview

The MTI Perfetto Plugin is a dynamic library that integrates ARM Fast Models' Model Trace Interface (MTI) with Google's Perfetto tracing system. It enables selective tracing of MTI events and converts them to Perfetto protocol buffer format for visualization in the Perfetto UI.

## Components

### 1. TraceSourceConfigManager (TraceSourceConfig.h/cpp)
Parser and manager for JSON-based trace source configuration.

**Features:**
- Loads trace source specifications from JSON configuration file
- Two specification methods:
  - **Full path matching**: `component.source` format (e.g., `Core0.INST`)
  - **Source name pattern matching**: Matches source across all components (e.g., `INST`)
- Case-insensitive source matching (configurable)
- Comprehensive error handling and validation
- Query API via `FindMatches(component, source)`

**Usage:**
```cpp
TraceSourceConfigManager config_mgr;
if (!config_mgr.LoadConfig("trace_sources_config.json")) {
    std::cerr << config_mgr.GetLastError() << std::endl;
    return false;
}

// Find matching sources
auto matches = config_mgr.FindMatches("Core0", "INST");
```

### 2. PerfettoTraceBuffer (MTIPerfettoPlugin.h/cpp)
In-memory buffer with threshold-based disk flushing for efficient trace data management.

**Features:**
- Pre-allocated in-memory buffer (default 10MB)
- High-water mark threshold (default 80%)
- Configurable flush behavior
- Lossless data writing via buffer overflow protection
- Append mode file writing to support multiple flush cycles

**Architecture:**
```
Simulation Events
      ↓
TraceEventCallback
      ↓
PerfettoTraceBuffer (RAM)
      ↓ (when high-water mark reached)
   Disk
```

**Usage:**
```cpp
PerfettoTraceBuffer buffer(10*1024*1024, 80, "/tmp/trace.pftrace");
buffer.Write(trace_packet_data, packet_size);
if (buffer.IsHighWaterMarkReached()) {
    buffer.Flush();
}
```

### 3. MTIPerfettoPlugin (MTIPerfettoPlugin.h/cpp)
Main plugin class that orchestrates trace source registration and event callback setup.

**Key Methods:**
- `RegisterSimulation()`: Loads configuration and initializes plugin
- `ScanAndRegisterTraceSources()`: Discovers available MTI trace sources and matches against configuration
- `GetConfigManager()`: Returns reference to configuration manager
- `GetTraceBuffer()`: Returns pointer to trace buffer
- `Finalize()`: Flushes remaining data and cleanup

**Registration Flow:**
```
MTI Plugin Entry Point
      ↓
GetCAInterface()
      ↓
OnSimulationRegistered(STI, config_file, output_file)
      ↓
MTIPerfettoPlugin::RegisterSimulation()
      ├─ Load JSON configuration
      ├─ Create trace buffer
      └─ Scan and register trace sources
```

### 4. TraceEventCallback (TraceEventCallback.h/cpp)
Handles MTI event callbacks and converts to Perfetto trace format.

**Features:**
- Static callback function compatible with MTI EventRecord callbacks
- Per-source track UUID generation (FNV-1a 64-bit hash)
- Event routing to trace buffer
- Automatic high-water mark checking
- Event counting for diagnostics

**Event Processing:**
```
MTI::EventRecord (from simulation)
      ↓
OnEventCallback (static dispatcher)
      ↓
HandleEvent (instance method)
      ├─ Extract fields (timestamp, PC, etc.)
      ├─ Generate Perfetto trace packet
      ├─ Write to trace buffer
      └─ Check high-water mark
```

### 5. MTIPerfettoPluginEntry (MTIPerfettoPluginEntry.cpp)
Plugin entry point following ARM Fast Models plugin interface.

**Exports:**
- `GetCAInterface()`: Main plugin interface entry point
- `OnSimulationRegistered()`: Called during simulation setup
- `OnSimulationFinalize()`: Called at simulation end

**Loading:**
```bash
fm_model --plugin libMTIPerfettoPlugin.so
# or
export FM_PLUGINS=libMTIPerfettoPlugin.so
```

## Configuration Format

The `trace_sources_config.json` file specifies which trace sources to enable:

```json
{
  "version": "1.0",
  "trace_sources": [
    {
      "name": "Core 0 Instructions",
      "path": "Core0.INST",
      "description": "Instruction trace from Core 0"
    },
    {
      "name": "Instructions - All Cores",
      "match_source_name": "INST",
      "description": "Matches INST from any component"
    }
  ],
  "matching_rules": {
    "case_sensitive": false
  }
}
```

## Data Flow

### Trace Collection Pipeline
```
Simulation Cycle
    ↓
MTI Event Generation (trace source fires)
    ↓
OnEventCallback() [Fast - no allocation]
    ↓
Extract fields (timestamp, PC, data)
    ↓
Generate Perfetto TracePacket
    ↓
Write to PerfettoTraceBuffer
    ↓
Check usage: usage >= 80% ?
    ├─ YES: Flush buffer to disk
    └─ NO: Continue accumulating
    ↓
At simulation end: Finalize() flushes remaining data
```

## Performance Characteristics

### Design Optimizations

1. **Callback Speed**
   - No dynamic allocation in hot path
   - Direct buffer writes
   - Minimal computation per event

2. **Memory Efficiency**
   - Bounded in-memory buffer (10MB default)
   - Automatic flush at high-water mark prevents overflow
   - Append-mode file writing

3. **File I/O Management**
   - Batched writes via high-water mark flushing
   - Multiple flush cycles during simulation
   - Reduced file system overhead

## Integration with ARM Fast Models

The plugin follows the standard MTI plugin interface pattern:

```cpp
extern "C" {
    eslapi::CAInterface* GetCAInterface();        // Plugin entry
    int OnSimulationRegistered(...);              // Registration callback
    int OnSimulationFinalize();                   // Cleanup callback
}
```

## Timestamp Handling

- MTI provides: Cycle counter from simulation scheduler
- Conversion: `nano_timestamp = cycle_count * ns_per_cycle + start_offset`
- Perfetto requires: All timestamps in nanoseconds (int64_t)
- Monotonicity: Enforced per track to ensure valid trace format

## Track Management

Each registered trace source gets a unique track UUID:

```cpp
uint64_t track_uuid = FNV1a_64bit_hash("ComponentName.SourceName");
```

This ensures:
- Distinct UI tracks for each source
- Consistent track identification across packets
- Support for multi-core and multi-source scenarios

## Building the Plugin

### Core Library Only (No MTI Dependencies)
```bash
mkdir build && cd build
cmake -DFM_INSTALL_DIR=/path/to/FastModels ..
cmake --build .
```

### Full Plugin with MTI Support
```bash
mkdir build && cd build
cmake -DFM_INSTALL_DIR=/path/to/ARM/FastModelsPortfolio_11.30 ..
cmake --build .
# Output: build/lib/libMTIPerfettoPlugin.so
```

## Testing

Core component tests verify:
- ✓ Buffer management and high-water mark flushing
- ✓ JSON configuration parsing
- ✓ Source matching (both full path and pattern)
- ✓ Track UUID generation
- ✓ Event counting

Run tests:
```bash
./mti_plugin_core_test
```

## Future Enhancements

1. **Perfetto SDK Integration**
   - Replace placeholder packet writing with actual SDK calls
   - Support for full ProtoZero encoding

2. **MTI Callback Implementation**
   - Implement actual MTI::TraceSource callback registration
   - Field extraction from MTI::EventRecord
   - Multi-core trace source iteration

3. **Advanced Features**
   - Custom annotations from event fields
   - Symbol resolution for instruction addresses
   - Performance counters and metrics
   - Dependency tracking between events

4. **Optimization**
   - Async flush capability (if MTI model allows)
   - Field-mask optimization for selective tracing
   - Timestamp correction for multi-core synchronization

## References

- ARM Fast Models Portfolio 11.30 Documentation
- Perfetto SDK: https://perfetto.dev
- MTI Examples: `ARM/FastModelsPortfolio_11.30/examples/MTI/`
- Integration Guide: `FAST_MODELS_PERFETTO_INTEGRATION.md`
