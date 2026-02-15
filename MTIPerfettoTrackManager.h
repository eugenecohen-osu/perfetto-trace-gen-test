/*!
 * \file   MTIPerfettoTrackManager.h
 * \brief  Manages Perfetto track UUIDs and descriptors for MTI trace sources
 * \date   February 2026
 */

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

/**
 * @brief Manages track UUID allocation and naming for Perfetto visualization
 *
 * Uses deterministic UUID allocation scheme:
 * - Instructions: 0x1000 + core_id
 * - Memory:       0x1100 + core_id
 * - Interrupts:   0x2000
 * - Counters:     0x2001
 *
 * This ensures consistent track UUIDs across multiple plugin invocations
 * and matches the test scenario patterns from trace_generator.cc.
 */
class MTIPerfettoTrackManager {
 public:
  MTIPerfettoTrackManager() = default;

  // Delete copy
  MTIPerfettoTrackManager(const MTIPerfettoTrackManager&) = delete;
  MTIPerfettoTrackManager& operator=(const MTIPerfettoTrackManager&) = delete;

  /**
   * @brief Allocate or retrieve track UUID for INST events on a core
   * @param core_id Core identifier from MTI component
   * @return Deterministic track UUID for this core's instruction track
   */
  uint64_t GetInstTrackUUID(uint32_t core_id) const {
    return 0x1000 + core_id;
  }

  /**
   * @brief Allocate or retrieve track UUID for MEM events on a core
   * @param core_id Core identifier
   * @return Deterministic track UUID for this core's memory track
   */
  uint64_t GetMemTrackUUID(uint32_t core_id) const {
    return 0x1100 + core_id;
  }

  /**
   * @brief Get track UUID for interrupt events (global)
   * @return Fixed UUID for all interrupt events
   */
  uint64_t GetInterruptTrackUUID() const {
    return 0x2000;
  }

  /**
   * @brief Get track UUID for counter events (global)
   * @return Fixed UUID for all counter events
   */
  uint64_t GetCounterTrackUUID() const {
    return 0x2001;
  }

  /**
   * @brief Register a core and generate its track name
   * @param core_id Core identifier
   * @param component_path Optional: Full component path for better naming
   *
   * Example: "socket0.css0.sysctrl.rse.cpu" → "Core 0 (RSE CPU)"
   */
  void RegisterCore(uint32_t core_id, const std::string& component_path = "");

  /**
   * @brief Get human-readable track name for instruction trace of a core
   * @param core_id Core identifier
   * @return Name suitable for Perfetto track descriptor
   */
  std::string GetInstTrackName(uint32_t core_id) const;

  /**
   * @brief Get human-readable track name for memory trace of a core
   * @param core_id Core identifier
   * @return Name suitable for Perfetto track descriptor
   */
  std::string GetMemTrackName(uint32_t core_id) const;

  /**
   * @brief Get list of all registered core IDs
   * @return Vector of core IDs that have been registered
   */
  std::vector<uint32_t> GetRegisteredCores() const;

  /**
   * @brief Get component path for a core (if available)
   * @param core_id Core identifier
   * @return Component path string, or "Unknown" if unregistered
   */
  std::string GetComponentPath(uint32_t core_id) const;

 private:
  // Map: core_id -> component_path (for better naming)
  std::map<uint32_t, std::string> core_info_;

  /**
   * @brief Extract simple core name from component path
   *
   * Example: "socket0.css0.sysctrl.rse.cpu" → "RSE-CPU"
   */
  std::string ExtractCoreLabel(const std::string& component_path) const;
};
