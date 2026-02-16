#ifndef TRACE_EVENT_CALLBACK_H
#define TRACE_EVENT_CALLBACK_H

#include "MTIPerfettoPlugin.h"
#include <string>
#include <cstdint>

/**
 * @brief Lightweight helper for MTI trace event callbacks.
 *
 * Maintains metadata (component name, source name, track UUID) for
 * a single MTI trace source. Event emission is now handled directly
 * by MTIPerfettoPlugin::EmitInstEvent() / EmitMemEvent(), so this
 * class only serves as a metadata holder and static callback thunk.
 */
class TraceEventCallback {
public:
    TraceEventCallback(MTIPerfettoPlugin* plugin,
                      const std::string& component_name,
                      const std::string& source_name);
    
    ~TraceEventCallback();
    
    /// Static thunk: MTI will call this with user_data = this.
    static void OnEventCallback(void* user_data, const void* event_record);
    
    /// Instance dispatch (increments event counter).
    void HandleEvent(const void* event_record);
    
    uint64_t GetTrackUUID() const;
    const std::string& GetComponentName() const;
    const std::string& GetSourceName() const;
    uint64_t GetEventCount() const;

    /// Generate a deterministic UUID from component+source name (FNV-1a).
    static uint64_t GenerateTrackUUID(const std::string& component,
                                     const std::string& source);

private:
    MTIPerfettoPlugin* plugin_;        ///< Reference to plugin
    std::string component_name_;       ///< Component name
    std::string source_name_;          ///< Source name
    uint64_t track_uuid_;              ///< Unique track identifier
    uint64_t event_count_;             ///< Number of events processed
};

#endif // TRACE_EVENT_CALLBACK_H

