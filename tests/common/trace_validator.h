#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

// Validation result
struct ValidationResult {
  bool is_valid = true;
  std::vector<std::string> errors;
  std::vector<std::string> warnings;
};

class TraceValidator {
 public:
  // Validate a .pftrace file
  ValidationResult Validate(const std::string& trace_path);

  // Get validation errors
  const std::vector<std::string>& GetErrors() const { return last_errors_; }

  // Get validation warnings
  const std::vector<std::string>& GetWarnings() const {
    return last_warnings_;
  }

 private:
  std::vector<std::string> last_errors_;
  std::vector<std::string> last_warnings_;

  // Validation helpers
  bool ValidateTimestampMonotonicity();
  bool ValidateTrackDescriptors();
  bool ValidateEventNesting();
  bool ValidateCounterTypes();
  bool ValidateFileFormat();

  // Event info for analysis
  struct EventInfo {
    uint64_t timestamp;
    uint64_t track_uuid;
    int type;  // 0=INSTANT, 1=BEGIN, 2=END, 3=COUNTER
    std::string name;
  };

  std::vector<EventInfo> parsed_events_;
  std::map<uint64_t, std::string> track_descriptors_;
};

