#ifndef MTI_PERFETTO_PLUGIN_H
#define MTI_PERFETTO_PLUGIN_H

#include "TraceSourceConfig.h"
#include "TimebaseConfig.h"
#include "MTIPerfettoTrackManager.h"
#include "MTI/ModelTraceInterface.h"
#include <string>
#include <memory>
#include <map>
#include <set>
#include <vector>
#include <cstdint>
#include <atomic>

// Forward declaration
namespace perfetto {
    class TracingSession;
}

/**
 * @brief MTI Perfetto plugin — streams trace events directly to file via Perfetto SDK.
 *
 * Uses Perfetto's write_into_file mode for lossless streaming. MTI callbacks
 * emit TRACE_EVENT calls directly (no intermediate buffer). A high-water-mark
 * mechanism calls FlushBlocking() every N events to drain Perfetto's internal
 * buffer to disk, blocking the simulation until the write completes.
 */
class MTIPerfettoPlugin {
public:
    /**
     * @brief Configuration for buffer management
     */
    struct BufferConfig {
        uint32_t buffer_size_kb = 32768;        ///< Perfetto buffer size (default 32MB)
        uint32_t high_water_mark_percent = 80;  ///< Flush threshold (0-100)
        uint32_t file_write_period_ms = 1000;   ///< Perfetto auto-write interval
        uint32_t estimated_bytes_per_event = 75; ///< For flush interval calculation
    };

    MTIPerfettoPlugin();
    ~MTIPerfettoPlugin();

    // Non-copyable
    MTIPerfettoPlugin(const MTIPerfettoPlugin&) = delete;
    MTIPerfettoPlugin& operator=(const MTIPerfettoPlugin&) = delete;

    /**
     * @brief Register simulation and initialize Perfetto streaming session.
     * @param sti SystemTraceInterface from simulation
     * @param config_file Path to trace source configuration JSON
     * @param output_file Path to output .pftrace file
     * @return true if registration successful
     */
    bool RegisterSimulation(MTI::SystemTraceInterface* sti,
                           const std::string& config_file,
                           const std::string& output_file);

    /**
     * @brief Emit an instruction event directly to Perfetto (called from MTI callback).
     *
     * This is the hot path. Writes a TRACE_EVENT_INSTANT and periodically
     * calls FlushBlocking() to drain the buffer to disk.
     *
     * @param ns Timestamp in nanoseconds (already converted from cycles)
     * @param pc Program counter value
     * @param core_id Core identifier (used for track UUID)
     */
    void EmitInstEvent(uint64_t ns, uint64_t pc, uint32_t core_id);

    /**
     * @brief Emit a memory access event directly to Perfetto.
     * @param ns Timestamp in nanoseconds
     * @param address Memory address
     * @param size Access size in bytes
     * @param is_read true for read, false for write
     * @param core_id Core identifier
     */
    void EmitMemEvent(uint64_t ns, uint64_t address, uint32_t size,
                      bool is_read, uint32_t core_id);

    /**
     * @brief Emit an interrupt begin event (slice start).
     * @param ns Timestamp in nanoseconds
     * @param irq_number IRQ number
     * @param core_id Core identifier
     */
    void EmitInterruptBegin(uint64_t ns, uint32_t irq_number, uint32_t core_id);

    /**
     * @brief Emit an interrupt end event (slice end).
     * @param ns Timestamp in nanoseconds
     * @param core_id Core identifier
     */
    void EmitInterruptEnd(uint64_t ns, uint32_t core_id);

    /**
     * @brief Finalize: flush all data, stop session, close file.
     * @return true if finalization successful
     */
    bool Finalize();

    TraceSourceConfigManager& GetConfigManager();
    MTIPerfettoTrackManager& GetTrackManager();
    const std::string& GetLastError() const;
    uint64_t GetEventCount() const;

    void SetTimebaseConfig(const TimebaseConfig& config);
    void SetBufferConfig(const BufferConfig& config);

private:
    TraceSourceConfigManager config_mgr_;
    MTIPerfettoTrackManager track_manager_;
    TimebaseConfig timebase_config_;
    BufferConfig buffer_config_;

    MTI::SystemTraceInterface* sti_ = nullptr;
    std::unique_ptr<perfetto::TracingSession> tracing_session_;
    std::string output_trace_file_;
    std::string last_error_;
    int output_fd_ = -1;

    std::atomic<uint64_t> event_count_{0};
    uint64_t flush_event_interval_ = 0;

    // Track which core_ids have had their track descriptors registered
    std::set<uint32_t> registered_tracks_;

    // Map of (component, source) pair to spec for callback dispatch
    std::map<std::pair<std::string, std::string>, TraceSourceSpec> configured_sources_;

    bool InitializePerfetto();
    bool ScanAndRegisterTraceSources();
    bool RegisterTraceSource(const std::string& component,
                            MTI::TraceSource* source,
                            const TraceSourceSpec& spec);

    /**
     * @brief Lazily create track descriptors for a core_id if not yet done.
     * Called on first event from a new core. NOT on the hot path after first call.
     */
    void EnsureTrackRegistered(uint32_t core_id);

    /**
     * @brief Check event count and flush if high-water mark reached.
     * Called after every EmitXxxEvent(). Blocks simulation on flush.
     */
    void MaybeFlush();
};

#endif // MTI_PERFETTO_PLUGIN_H
