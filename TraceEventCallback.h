#ifndef TRACE_EVENT_CALLBACK_H
#define TRACE_EVENT_CALLBACK_H

#include "MTIPerfettoPlugin.h"
#include <string>
#include <cstdint>
#include <map>

/**
 * @brief Handles MTI trace event callbacks and writes Perfetto trace data
 * 
 * This class manages the conversion of MTI::EventRecord objects into Perfetto
 * protocol buffer format. It maintains track UUIDs for each distinct trace
 * source and writes events to the shared trace buffer.
 */
class TraceEventCallback {
public:
    /**
     * @brief Constructor
     * @param plugin Reference to the MTI Perfetto plugin
     * @param component_name Name of the component generating events
     * @param source_name Name of the trace source
     */
    TraceEventCallback(MTIPerfettoPlugin* plugin,
                      const std::string& component_name,
                      const std::string& source_name);
    
    /**
     * @brief Destructor
     */
    ~TraceEventCallback();
    
    /**
     * @brief Static callback function compatible with MTI::EventRecord callback
     * 
     * This is the function pointer that MTI will call for each trace event.
     * It retrieves the TraceEventCallback instance from user_data and dispatches
     * to the instance method.
     * 
     * @param user_data Opaque pointer to TraceEventCallback instance
     * @param event_record The MTI event record (event data)
     */
    static void OnEventCallback(void* user_data, const void* event_record);
    
    /**
     * @brief Instance method called for each trace event
     * @param event_record The MTI event record
     */
    void HandleEvent(const void* event_record);
    
    /**
     * @brief Get track UUID for this trace source
     * @return 64-bit globally unique track identifier
     */
    uint64_t GetTrackUUID() const;
    
    /**
     * @brief Get component name
     * @return Component name
     */
    const std::string& GetComponentName() const;
    
    /**
     * @brief Get source name
     * @return Source name
     */
    const std::string& GetSourceName() const;
    
    /**
     * @brief Get event count processed by this callback
     * @return Number of events handled
     */
    uint64_t GetEventCount() const;

private:
    MTIPerfettoPlugin* plugin_;        ///< Reference to plugin
    std::string component_name_;       ///< Component name
    std::string source_name_;          ///< Source name
    uint64_t track_uuid_;              ///< Unique track identifier
    uint64_t event_count_;             ///< Number of events processed
    
    /**
     * @brief Generate a unique track UUID based on component and source
     * @param component Component name
     * @param source Source name
     * @return Unique 64-bit track identifier
     */
    static uint64_t GenerateTrackUUID(const std::string& component,
                                     const std::string& source);
    
    /**
     * @brief Write Perfetto track descriptor packet
     * 
     * This creates a track descriptor in the Perfetto trace that identifies
     * this trace source to the UI/parser.
     * 
     * @return true if write successful
     */
    bool WriteTrackDescriptor();
    
    /**
     * @brief Extract field value from MTI event record
     * 
     * Retrieves a numeric field value from an MTI EventRecord using the
     * standard MTI::EventRecord::Get<T>() pattern.
     * 
     * @param event_record The event record
     * @param field_index Index of the field to extract
     * @return Field value as uint64_t (caller responsible for type interpretation)
     */
    uint64_t ExtractFieldValue(const void* event_record, int field_index);
    
    /**
     * @brief Write a slice begin event to Perfetto trace
     * @param timestamp Event timestamp in nanoseconds
     * @param category Event category
     * @param name Event name
     * @return true if write successful
     */
    bool WriteSliceBegin(uint64_t timestamp, const char* category, const char* name);
    
    /**
     * @brief Write a slice end event to Perfetto trace
     * @param timestamp Event timestamp in nanoseconds
     * @return true if write successful
     */
    bool WriteSliceEnd(uint64_t timestamp);
    
    /**
     * @brief Write a counter event to Perfetto trace
     * @param timestamp Event timestamp in nanoseconds
     * @param category Event category
     * @param name Counter name
     * @param value Counter value
     * @return true if write successful
     */
    bool WriteCounter(uint64_t timestamp, const char* category,
                     const char* name, int64_t value);
};

#endif // TRACE_EVENT_CALLBACK_H
