#include "TraceEventCallback.h"
#include <cstdio>

// FNV-1a 64-bit hash helper
static uint64_t SimpleHash(const std::string& str) {
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : str) {
        hash ^= c;
        hash *= 1099511628211ULL;
    }
    return hash;
}

TraceEventCallback::TraceEventCallback(MTIPerfettoPlugin* plugin,
                                       const std::string& component_name,
                                       const std::string& source_name)
    : plugin_(plugin),
      component_name_(component_name),
      source_name_(source_name),
      track_uuid_(GenerateTrackUUID(component_name, source_name)),
      event_count_(0) {
    fprintf(stderr, "[TraceEventCallback] Initialized for %s.%s (UUID: 0x%016lx)\n",
            component_name_.c_str(), source_name_.c_str(), track_uuid_);
}

TraceEventCallback::~TraceEventCallback() {
    fprintf(stderr, "[TraceEventCallback] Finalized %s.%s - processed %lu events\n",
            component_name_.c_str(), source_name_.c_str(), event_count_);
}

void TraceEventCallback::OnEventCallback(void* user_data, const void* event_record) {
    if (!user_data || !event_record) return;
    static_cast<TraceEventCallback*>(user_data)->HandleEvent(event_record);
}

void TraceEventCallback::HandleEvent(const void* /*event_record*/) {
    event_count_++;
    // Actual event emission is done via MTIPerfettoPlugin::EmitInstEvent()
    // or EmitMemEvent() called from the MTI callback thunk directly.
}

uint64_t TraceEventCallback::GetTrackUUID() const { return track_uuid_; }
const std::string& TraceEventCallback::GetComponentName() const { return component_name_; }
const std::string& TraceEventCallback::GetSourceName() const { return source_name_; }
uint64_t TraceEventCallback::GetEventCount() const { return event_count_; }

uint64_t TraceEventCallback::GenerateTrackUUID(const std::string& component,
                                              const std::string& source) {
    return SimpleHash(component + "." + source);
}

