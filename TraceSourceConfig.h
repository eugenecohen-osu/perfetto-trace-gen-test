#ifndef TRACE_SOURCE_CONFIG_H
#define TRACE_SOURCE_CONFIG_H

#include <string>
#include <vector>
#include <memory>

/**
 * @brief Configuration for a single trace source
 */
struct TraceSourceSpec {
    std::string name;                  ///< Human-readable name
    std::string path;                  ///< Full path specification (component.source), if provided
    std::string match_source_name;     ///< Source name pattern to match, if provided
    std::string description;           ///< Description of the trace source
    
    /**
     * @brief Check if this spec uses full path matching
     * @return true if path is specified, false otherwise
     */
    bool IsFullPath() const;
    
    /**
     * @brief Check if this spec uses source name matching
     * @return true if match_source_name is specified, false otherwise
     */
    bool IsSourceNameMatch() const;
    
    /**
     * @brief Check if a given component.source path matches this spec
     * @param component_name Component name
     * @param source_name Source name
     * @return true if the path matches this spec
     */
    bool Matches(const std::string& component_name, const std::string& source_name) const;
};

/**
 * @brief Parser and manager for trace source configuration
 */
class TraceSourceConfigManager {
public:
    /**
     * @brief Constructor
     */
    TraceSourceConfigManager();
    
    /**
     * @brief Load and parse trace source configuration from JSON file
     * @param config_file_path Path to the trace source configuration JSON file
     * @return true if configuration loaded successfully, false otherwise
     */
    bool LoadConfig(const std::string& config_file_path);
    
    /**
     * @brief Get all configured trace sources
     * @return Vector of trace source specifications
     */
    const std::vector<TraceSourceSpec>& GetTraceSources() const;
    
    /**
     * @brief Find matching trace source specs for a given component and source
     * @param component_name Component name
     * @param source_name Source name
     * @return Vector of matching trace source specs
     */
    std::vector<TraceSourceSpec> FindMatches(const std::string& component_name,
                                             const std::string& source_name) const;
    
    /**
     * @brief Get the last error message
     * @return Error message from last operation
     */
    const std::string& GetLastError() const;
    
    /**
     * @brief Get configuration version
     * @return Version string from configuration file
     */
    const std::string& GetVersion() const;
    
    /**
     * @brief Check if configuration is case-sensitive for source name matching
     * @return true if case-sensitive, false otherwise
     */
    bool IsCaseSensitive() const;

private:
    std::vector<TraceSourceSpec> trace_sources_; ///< Loaded trace source specifications
    std::string last_error_;                      ///< Last error message
    std::string version_;                         ///< Configuration version
    bool case_sensitive_;                         ///< Case sensitivity for matching
    
    /**
     * @brief Parse trace sources array from JSON document
     * @param config_value The JSON object containing trace_sources array
     * @return true if parsing succeeded, false otherwise
     */
    bool ParseTraceSources(const void* config_value);
};

#endif // TRACE_SOURCE_CONFIG_H
