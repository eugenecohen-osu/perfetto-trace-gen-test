#include "TraceSourceConfig.h"
#include <iostream>
#include <iomanip>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <config_file>" << std::endl;
        return 1;
    }
    
    TraceSourceConfigManager config_mgr;
    
    std::cout << "Loading trace source configuration from: " << argv[1] << std::endl;
    
    if (!config_mgr.LoadConfig(argv[1])) {
        std::cerr << "Error: " << config_mgr.GetLastError() << std::endl;
        return 1;
    }
    
    std::cout << "\n=== Configuration Loaded Successfully ===" << std::endl;
    std::cout << "Version: " << config_mgr.GetVersion() << std::endl;
    std::cout << "Case Sensitive: " << (config_mgr.IsCaseSensitive() ? "Yes" : "No") << std::endl;
    
    const auto& sources = config_mgr.GetTraceSources();
    std::cout << "\nTotal Trace Sources: " << sources.size() << std::endl;
    
    std::cout << "\n=== Configured Trace Sources ===" << std::endl;
    for (size_t i = 0; i < sources.size(); ++i) {
        std::cout << "\n[" << (i + 1) << "] " << sources[i].name << std::endl;
        
        if (sources[i].IsFullPath()) {
            std::cout << "    Type: Full Path" << std::endl;
            std::cout << "    Path: " << sources[i].path << std::endl;
        } else if (sources[i].IsSourceNameMatch()) {
            std::cout << "    Type: Source Name Match" << std::endl;
            std::cout << "    Pattern: " << sources[i].match_source_name << std::endl;
        }
        
        if (!sources[i].description.empty()) {
            std::cout << "    Description: " << sources[i].description << std::endl;
        }
    }
    
    // Test matching
    std::cout << "\n=== Testing Source Matching ===" << std::endl;
    
    std::vector<std::pair<std::string, std::string>> test_cases = {
        {"Core0", "INST"},
        {"Core1", "INST"},
        {"Core0", "PIPE"},
        {"GIC", "INTERRUPT"},
        {"Core0", "MEMACCESS"},
        {"L2Cache", "CACHE"}
    };
    
    for (const auto& test : test_cases) {
        std::cout << "\nSearching for: " << test.first << "." << test.second << std::endl;
        auto matches = config_mgr.FindMatches(test.first, test.second);
        
        if (matches.empty()) {
            std::cout << "  No matches" << std::endl;
        } else {
            std::cout << "  Found " << matches.size() << " match(es):" << std::endl;
            for (const auto& match : matches) {
                std::cout << "    - " << match.name << std::endl;
            }
        }
    }
    
    return 0;
}
