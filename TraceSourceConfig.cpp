#include "TraceSourceConfig.h"
#include <rapidjson/document.h>
#include <rapidjson/istreamwrapper.h>
#include <rapidjson/error/en.h>
#include <fstream>
#include <algorithm>
#include <cctype>

using namespace rapidjson;

// TraceSourceSpec implementation
bool TraceSourceSpec::IsFullPath() const {
    return !path.empty();
}

bool TraceSourceSpec::IsSourceNameMatch() const {
    return !match_source_name.empty();
}

bool TraceSourceSpec::Matches(const std::string& component_name, 
                               const std::string& source_name) const {
    if (IsFullPath()) {
        // Full path matching: component.source
        std::string full_path = component_name + "." + source_name;
        
        // Case-insensitive comparison
        std::string spec_path = path;
        std::string test_path = full_path;
        
        std::transform(spec_path.begin(), spec_path.end(), spec_path.begin(),
                      [](unsigned char c) { return std::tolower(c); });
        std::transform(test_path.begin(), test_path.end(), test_path.begin(),
                      [](unsigned char c) { return std::tolower(c); });
        
        return spec_path == test_path;
    } 
    else if (IsSourceNameMatch()) {
        // Source name pattern matching
        std::string spec_name = match_source_name;
        std::string test_name = source_name;
        
        // Case-insensitive comparison
        std::transform(spec_name.begin(), spec_name.end(), spec_name.begin(),
                      [](unsigned char c) { return std::tolower(c); });
        std::transform(test_name.begin(), test_name.end(), test_name.begin(),
                      [](unsigned char c) { return std::tolower(c); });
        
        return spec_name == test_name;
    }
    
    return false;
}

// TraceSourceConfigManager implementation
TraceSourceConfigManager::TraceSourceConfigManager()
    : case_sensitive_(false) {
}

bool TraceSourceConfigManager::LoadConfig(const std::string& config_file_path) {
    // Open and read JSON file
    std::ifstream config_file(config_file_path);
    if (!config_file.is_open()) {
        last_error_ = "Failed to open config file: " + config_file_path;
        return false;
    }
    
    // Parse JSON
    IStreamWrapper isw(config_file);
    Document doc;
    if (doc.ParseStream(isw).HasParseError()) {
        last_error_ = "JSON parse error: ";
        last_error_ += GetParseError_En(doc.GetParseError());
        last_error_ += " at offset " + std::to_string(doc.GetErrorOffset());
        return false;
    }
    
    // Extract version if present
    if (doc.HasMember("version") && doc["version"].IsString()) {
        version_ = doc["version"].GetString();
    }
    
    // Extract matching rules if present
    if (doc.HasMember("matching_rules") && doc["matching_rules"].IsObject()) {
        const Value& rules = doc["matching_rules"];
        if (rules.HasMember("case_sensitive") && rules["case_sensitive"].IsBool()) {
            case_sensitive_ = rules["case_sensitive"].GetBool();
        }
    }
    
    // Parse trace sources
    if (!ParseTraceSources(&doc)) {
        return false;
    }
    
    return true;
}

bool TraceSourceConfigManager::ParseTraceSources(const void* config_value) {
    const Document* doc = static_cast<const Document*>(config_value);
    
    if (!doc->HasMember("trace_sources")) {
        last_error_ = "Missing 'trace_sources' array in configuration";
        return false;
    }
    
    const Value& sources_array = (*doc)["trace_sources"];
    if (!sources_array.IsArray()) {
        last_error_ = "'trace_sources' is not an array";
        return false;
    }
    
    trace_sources_.clear();
    
    for (SizeType i = 0; i < sources_array.Size(); ++i) {
        const Value& source_obj = sources_array[i];
        
        if (!source_obj.IsObject()) {
            last_error_ = "Trace source entry " + std::to_string(i) + " is not an object";
            return false;
        }
        
        TraceSourceSpec spec;
        
        // Extract name (required)
        if (!source_obj.HasMember("name") || !source_obj["name"].IsString()) {
            last_error_ = "Trace source entry " + std::to_string(i) + " missing required 'name' field";
            return false;
        }
        spec.name = source_obj["name"].GetString();
        
        // Extract path or match_source_name (one of them required)
        bool has_path = source_obj.HasMember("path") && source_obj["path"].IsString();
        bool has_match = source_obj.HasMember("match_source_name") && 
                        source_obj["match_source_name"].IsString();
        
        if (!has_path && !has_match) {
            last_error_ = "Trace source '" + spec.name + 
                         "' must have either 'path' or 'match_source_name'";
            return false;
        }
        
        if (has_path && has_match) {
            last_error_ = "Trace source '" + spec.name + 
                         "' cannot have both 'path' and 'match_source_name'";
            return false;
        }
        
        if (has_path) {
            spec.path = source_obj["path"].GetString();
        }
        
        if (has_match) {
            spec.match_source_name = source_obj["match_source_name"].GetString();
        }
        
        // Extract description (optional)
        if (source_obj.HasMember("description") && source_obj["description"].IsString()) {
            spec.description = source_obj["description"].GetString();
        }
        
        trace_sources_.push_back(spec);
    }
    
    if (trace_sources_.empty()) {
        last_error_ = "No trace sources configured";
        return false;
    }
    
    return true;
}

const std::vector<TraceSourceSpec>& TraceSourceConfigManager::GetTraceSources() const {
    return trace_sources_;
}

std::vector<TraceSourceSpec> TraceSourceConfigManager::FindMatches(
    const std::string& component_name,
    const std::string& source_name) const {
    
    std::vector<TraceSourceSpec> matches;
    
    for (const auto& spec : trace_sources_) {
        if (spec.Matches(component_name, source_name)) {
            matches.push_back(spec);
        }
    }
    
    return matches;
}

const std::string& TraceSourceConfigManager::GetLastError() const {
    return last_error_;
}

const std::string& TraceSourceConfigManager::GetVersion() const {
    return version_;
}

bool TraceSourceConfigManager::IsCaseSensitive() const {
    return case_sensitive_;
}
