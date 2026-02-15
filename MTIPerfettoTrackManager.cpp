/*!
 * \file   MTIPerfettoTrackManager.cpp
 * \brief  Implementation of Perfetto track management
 * \date   February 2026
 */

#include "MTIPerfettoTrackManager.h"
#include <algorithm>
#include <cstdio>
#include <sstream>

void MTIPerfettoTrackManager::RegisterCore(uint32_t core_id,
                                            const std::string& component_path) {
  // Store component path if provided
  if (!component_path.empty()) {
    core_info_[core_id] = component_path;
  }

  if (component_path.empty() && core_info_.find(core_id) == core_info_.end()) {
    // No path provided and not previously registered - use default
    char buffer[64];
    snprintf(buffer, sizeof(buffer), "Core %u", core_id);
    core_info_[core_id] = std::string(buffer);
  }
}

std::string MTIPerfettoTrackManager::GetInstTrackName(uint32_t core_id) const {
  auto it = core_info_.find(core_id);
  if (it != core_info_.end() && !it->second.empty()) {
    // Extract component label and append instruction track designation
    std::string label = ExtractCoreLabel(it->second);
    return label + " - Instructions";
  }

  // Fallback to simple naming
  char buffer[64];
  snprintf(buffer, sizeof(buffer), "Core %u - Instructions", core_id);
  return std::string(buffer);
}

std::string MTIPerfettoTrackManager::GetMemTrackName(uint32_t core_id) const {
  auto it = core_info_.find(core_id);
  if (it != core_info_.end() && !it->second.empty()) {
    std::string label = ExtractCoreLabel(it->second);
    return label + " - Memory";
  }

  char buffer[64];
  snprintf(buffer, sizeof(buffer), "Core %u - Memory", core_id);
  return std::string(buffer);
}

std::vector<uint32_t> MTIPerfettoTrackManager::GetRegisteredCores() const {
  std::vector<uint32_t> cores;
  for (const auto& pair : core_info_) {
    cores.push_back(pair.first);
  }
  std::sort(cores.begin(), cores.end());
  return cores;
}

std::string MTIPerfettoTrackManager::GetComponentPath(uint32_t core_id) const {
  auto it = core_info_.find(core_id);
  if (it != core_info_.end()) {
    return it->second;
  }
  return "Unknown";
}

std::string MTIPerfettoTrackManager::ExtractCoreLabel(
    const std::string& component_path) const {
  // Extract meaningful label from MTI component path
  // Example: "socket0.css0.sysctrl.rse.cpu" → "RSE-CPU"
  //          "socket0.css0.gic"               → "GIC"

  std::istringstream iss(component_path);
  std::string token;
  std::string last_meaningful;

  while (std::getline(iss, token, '.')) {
    // Skip socket and css identifiers, keep meaningful components
    if (token != "socket0" && token != "css0" && token != "css1" &&
        !token.empty() && token.find_first_of("0123456789") == std::string::npos) {
      last_meaningful = token;
    }
  }

  if (!last_meaningful.empty()) {
    // Convert to uppercase and shorten
    std::string result = last_meaningful;
    // Make it uppercase
    std::transform(result.begin(), result.end(), result.begin(), ::toupper);
    return "Core - " + result;
  }

  // Fallback: return last token
  if (!component_path.empty()) {
    size_t last_dot = component_path.find_last_of('.');
    if (last_dot != std::string::npos) {
      std::string last_part = component_path.substr(last_dot + 1);
      std::transform(last_part.begin(), last_part.end(), last_part.begin(),
                     ::toupper);
      return "Core - " + last_part;
    }
  }

  return "Core - Unknown";
}
