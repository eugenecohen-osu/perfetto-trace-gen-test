#pragma once

#include <cstdint>
#include <string>

// Timebase configuration for converting simulation cycles to nanoseconds
struct TimebaseConfig {
  // CPU frequency in Hz (default: 1 GHz)
  uint64_t frequency_hz = 1'000'000'000;

  // Optional: Number of cores (for multi-core scenarios)
  uint32_t num_cores = 1;

  // Optional: Simulation cycle offset (for resuming traces)
  uint64_t cycle_offset = 0;

  // Optional: Real-world trace start time in ns (or 0 for relative time)
  uint64_t trace_start_ns = 0;

  // Optional: Trace duration in cycles (for planning buffer size)
  uint64_t trace_duration_cycles = 0;

  // Compute nanoseconds per cycle
  uint64_t NsPerCycle() const { return 1'000'000'000 / frequency_hz; }

  // Convert simulation cycle to Perfetto timestamp (nanoseconds)
  uint64_t CycleToNs(uint64_t cycle) const {
    return (cycle - cycle_offset) * NsPerCycle() + trace_start_ns;
  }

  // Convert Perfetto timestamp to simulation cycle
  uint64_t NsToCycle(uint64_t ns) const {
    return (ns - trace_start_ns) / NsPerCycle() + cycle_offset;
  }

  // Validate configuration
  bool IsValid() const {
    if (frequency_hz == 0) {
      return false;  // Division by zero
    }
    if (cycle_offset > trace_start_ns && trace_start_ns != 0) {
      // Warn: cycle_offset might be in wrong units
    }
    return true;
  }

  // Create standard configurations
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
};

