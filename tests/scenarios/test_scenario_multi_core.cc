#include "trace_generator.h"
#include "trace_validator.h"

#include <cstdio>

// Test: Multi-core trace
// Pattern: 4 cores with per-core tracks
// Expected: 4 separate timeline tracks, one per core
int main() {
  printf("=== Multi-Core Trace Test ===\n");

  // Configuration: 1 GHz, 4 cores
  TimebaseConfig config = TimebaseConfig::FrequencyGHz(1.0);
  config.num_cores = 4;
  config.trace_duration_cycles = 50'000;

  TraceGenerator gen(config);
  gen.SetTraceCategory("arm.fastmodels");

  printf("Generating multi-core trace: 4 cores, 50,000 cycles...\n");

  // All cores executing in parallel with different instruction sequences
  for (uint64_t cycle = 0; cycle < 50'000; ++cycle) {
    for (uint32_t core = 0; core < 4; ++core) {
      // Each core has independent PC sequences
      uint64_t pc = 0x80000000 + core * 0x10000 + (cycle * 4) % 0x8000;
      gen.AddInstruction(cycle, pc, core);
    }

    // Core 0: Occasional memory load
    if (cycle % 15 == 0) {
      uint64_t addr = 0xA0000000 + (cycle * 8) % 0x1000;
      gen.AddMemoryAccess(cycle, addr, 4, true, 0);
    }

    // Core 1: Occasional memory store
    if (cycle % 17 == 0) {
      uint64_t addr = 0xA1000000 + (cycle * 8) % 0x1000;
      gen.AddMemoryAccess(cycle, addr, 8, false, 1);
    }

    // Progress
    if (cycle % 10'000 == 0 && cycle > 0) {
      printf("  %lu/50000 cycles generated...\n", cycle);
    }
  }

  // Add some interrupts on different cores at different times
  gen.AddInterrupt(10'000, 10'100, 3, "IRQ3_Core0");
  gen.AddInterrupt(25'000, 25'050, 7, "IRQ7_Core2");

  // Finalize and write
  printf("Writing trace to file...\n");
  gen.Finalize("multi_core_trace.pftrace");

  // Print statistics
  auto counts = gen.GetEventCountByType();
  printf("\nTrace Statistics:\n");
  printf("  Instructions: %zu\n", counts["INST"]);
  printf("  Memory:       %zu\n", counts["MEM"]);
  printf("  Interrupts:   %zu (as slices)\n", counts["INT"]);
  printf("  Counters:     %zu\n", counts["CTR"]);
  printf("  Total:        %zu\n", gen.GetEventCount());
  printf("  Duration:     50,000 cycles @ 1 GHz = 50 µs\n");

  printf("\nCore Summary:\n");
  printf("  Core 0: PC range 0x80000000-0x8FFFF\n");
  printf("  Core 1: PC range 0x80010000-0x8FFFF\n");
  printf("  Core 2: PC range 0x80020000-0x8FFFF\n");
  printf("  Core 3: PC range 0x80030000-0x8FFFF\n");

  printf("\nTrace generation complete!\n");
  printf("Output: multi_core_trace.pftrace\n");
  printf("Expected: 4 separate tracks with independent instruction timelines\n");
  printf("View in Perfetto UI: https://ui.perfetto.dev\n");

  return 0;
}

