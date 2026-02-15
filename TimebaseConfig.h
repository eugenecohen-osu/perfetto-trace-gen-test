/*!
 * \file   TimebaseConfig.h
 * \brief  Timebase configuration for converting simulation cycles to nanoseconds
 * \date   February 2026
 */

#pragma once

#include <cstdint>
#include <string>

/**
 * @brief Configuration for converting simulation cycles to Perfetto timestamps
 *
 * Adapted from tests/common/timebase_config.h
 * Provides conversion between simulation cycles and nanosecond timestamps needed
 * by Perfetto for trace visualization.
 */
struct TimebaseConfig {
  // CPU frequency in Hz (default: 1 GHz)
  uint64_t frequency_hz = 1'000'000'000;

  // Number of CPU cores
  uint32_t num_cores = 1;

  // Simulation cycle offset (for resuming traces or aligning timestamps)
  uint64_t cycle_offset = 0;

  // Real-world trace start time in ns (0 = relative time from start)
  uint64_t trace_start_ns = 0;

  // Optional: Trace duration in cycles (for buffer size planning)
  uint64_t trace_duration_cycles = 0;

  /**
   * @brief Compute nanoseconds per cycle at configured frequency
   * @return ns_per_cycle: 1e9 / frequency_hz
   */
  uint64_t NsPerCycle() const {
    return 1'000'000'000 / frequency_hz;
  }

  /**
   * @brief Convert simulation cycle number to Perfetto timestamp (nanoseconds)
   * @param cycle Simulation cycle from MTI::EventRecord::GetSimulationTime()
   * @return Nanosecond timestamp for Perfetto TracePacket
   *
   * Formula: (cycle - cycle_offset) * ns_per_cycle + trace_start_ns
   */
  uint64_t CycleToNs(uint64_t cycle) const {
    return (cycle - cycle_offset) * NsPerCycle() + trace_start_ns;
  }

  /**
   * @brief Convert Perfetto timestamp back to simulation cycle (for validation)
   * @param ns Nanosecond timestamp
   * @return Estimated simulation cycle
   */
  uint64_t NsToCycle(uint64_t ns) const {
    if (trace_start_ns > ns) return cycle_offset;
    return (ns - trace_start_ns) / NsPerCycle() + cycle_offset;
  }

  /**
   * @brief Validate configuration for consistency
   * @return true if configuration is valid
   */
  bool IsValid() const {
    if (frequency_hz == 0) {
      return false;  // Division by zero
    }
    return true;
  }

  // --- Factory methods for common configurations ---

  static TimebaseConfig FrequencyHz(uint64_t hz) {
    TimebaseConfig cfg;
    cfg.frequency_hz = hz;
    return cfg;
  }

  static TimebaseConfig FrequencyGHz(double ghz) {
    TimebaseConfig cfg;
    cfg.frequency_hz = static_cast<uint64_t>(ghz * 1'000'000'000);
    return cfg;
  }

  static TimebaseConfig FrequencyMHz(double mhz) {
    TimebaseConfig cfg;
    cfg.frequency_hz = static_cast<uint64_t>(mhz * 1'000'000);
    return cfg;
  }

  static TimebaseConfig FrequencyKHz(double khz) {
    TimebaseConfig cfg;
    cfg.frequency_hz = static_cast<uint64_t>(khz * 1'000);
    return cfg;
  }
};
