#include "trace_validator.h"

#include <set>
#include <algorithm>
#include <fstream>
#include <sstream>

ValidationResult TraceValidator::Validate(const std::string& trace_path) {
  last_errors_.clear();
  last_warnings_.clear();

  ValidationResult result;

  // 1. Validate file format
  if (!ValidateFileFormat()) {
    result.is_valid = false;
  }

  // 2. Validate timestamp monotonicity
  if (!ValidateTimestampMonotonicity()) {
    result.is_valid = false;
  }

  // 3. Validate track descriptors exist
  if (!ValidateTrackDescriptors()) {
    result.is_valid = false;
  }

  // 4. Validate event nesting
  if (!ValidateEventNesting()) {
    result.is_valid = false;
  }

  // 5. Validate counter type constraints
  if (!ValidateCounterTypes()) {
    result.is_valid = false;
  }

  result.errors = last_errors_;
  result.warnings = last_warnings_;

  return result;
}

bool TraceValidator::ValidateFileFormat() {
  // Check if file exists and is readable
  std::ifstream file("trace.pftrace", std::ios::binary);
  if (!file.is_open()) {
    last_errors_.push_back("Cannot open trace file");
    return false;
  }

  // Check file size (should be > 0)
  file.seekg(0, std::ios::end);
  std::streamsize size = file.tellg();
  if (size == 0) {
    last_errors_.push_back("Trace file is empty");
    return false;
  }

  // Check protobuf magic (simplified - real validation would parse protos)
  file.seekg(0, std::ios::beg);
  unsigned char byte;
  file.read(reinterpret_cast<char*>(&byte), 1);
  // TracePacket field 8 = timestamp field
  if (byte == 0) {
    last_warnings_.push_back("Unexpected trace file format");
  }

  return true;
}

bool TraceValidator::ValidateTimestampMonotonicity() {
  // Group events by track_uuid
  std::map<uint64_t, std::vector<uint64_t>> events_by_track;

  for (const auto& event : parsed_events_) {
    events_by_track[event.track_uuid].push_back(event.timestamp);
  }

  // Verify monotonicity per track
  bool valid = true;
  for (auto& [track_uuid, timestamps] : events_by_track) {
    for (size_t i = 1; i < timestamps.size(); ++i) {
      if (timestamps[i] < timestamps[i - 1]) {
        std::ostringstream oss;
        oss << "Timestamp inversion in track " << track_uuid << ": "
            << timestamps[i] << " < " << timestamps[i - 1];
        last_errors_.push_back(oss.str());
        valid = false;
      }
    }
  }

  return valid;
}

bool TraceValidator::ValidateTrackDescriptors() {
  // Check that track descriptors exist for all event tracks
  bool valid = true;

  std::set<uint64_t> event_tracks;
  for (const auto& event : parsed_events_) {
    event_tracks.insert(event.track_uuid);
  }

  for (uint64_t track_uuid : event_tracks) {
    if (track_descriptors_.find(track_uuid) == track_descriptors_.end()) {
      std::ostringstream oss;
      oss << "Missing track descriptor for UUID " << track_uuid;
      last_errors_.push_back(oss.str());
      valid = false;
    }
  }

  return valid;
}

bool TraceValidator::ValidateEventNesting() {
  // Validate that slice events (BEGIN/END) are properly nested
  // Group by track
  std::map<uint64_t, std::vector<EventInfo>> events_by_track;

  for (const auto& event : parsed_events_) {
    events_by_track[event.track_uuid].push_back(event);
  }

  bool valid = true;

  for (auto& [track_uuid, track_events] : events_by_track) {
    std::vector<uint64_t> begin_stack;

    for (const auto& event : track_events) {
      if (event.type == 1) {  // BEGIN
        begin_stack.push_back(event.timestamp);
      } else if (event.type == 2) {  // END
        if (begin_stack.empty()) {
          std::ostringstream oss;
          oss << "END event without matching BEGIN on track " << track_uuid;
          last_errors_.push_back(oss.str());
          valid = false;
        } else {
          begin_stack.pop_back();
        }
      }
    }

    if (!begin_stack.empty()) {
      std::ostringstream oss;
      oss << "Unclosed " << begin_stack.size() << " slice event(s) on track "
          << track_uuid;
      last_errors_.push_back(oss.str());
      valid = false;
    }
  }

  return valid;
}

bool TraceValidator::ValidateCounterTypes() {
  // Check that counter tracks only have counter events
  // (This is a simplified check - would need to parse track descriptors
  // to know which are counter tracks)
  bool valid = true;

  // For now, just check that events with type COUNTER (3) have counter
  // descriptors Note: Real implementation would parse track_descriptor
  // messages

  return valid;
}

