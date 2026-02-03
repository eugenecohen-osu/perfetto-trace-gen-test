#include "trace_generator.h"
#include "trace_validator.h"

#include <cstdio>

// Test: Instruction-heavy workload
// Pattern: High-frequency instruction trace with occasional memory access
// Expected: Dense INST track with sparse MEM annotations
int main() {
  printf("=== Instruction-Heavy Trace Test ===\n");

  // Configuration: 1 GHz, 4 cores
  TimebaseConfig config = TimebaseConfig::FrequencyGHz(1.0);
  config.num_cores = 4;
  config.trace_duration_cycles = 100'000;

  TraceGenerator gen(config);
  gen.SetTraceCategory("arm.fastmodels");

  printf("Generating instruction trace for 4 cores, 100,000 cycles...\n");

  // 4 cores executing in parallel
  for (uint64_t cycle = 0; cycle < 100'000; ++cycle) {
    for (uint32_t core = 0; core < 4; ++core) {
      // Different PC per core using cycle XOR core_id for pseudo-random
      uint64_t pc = 0x80000000 + ((cycle ^ core) * 4) % 0x10000;
      gen.AddInstruction(cycle, pc, core);
    }

    // Occasional memory access (every 10 cycles)
    if (cycle % 10 == 0) {
      uint64_t addr = 0xA0000000 + (cycle * 8) % 0x10000;
      // Memory access on alternating cores
      uint32_t core = (cycle / 10) % 4;
      gen.AddMemoryAccess(cycle, addr, 8, true, core);  // Load
    }

    // Progress indicator
    if (cycle % 20'000 == 0 && cycle > 0) {
      printf("  %lu/100000 cycles generated...\n", cycle);
    }
  }

  // Finalize and write
  printf("Writing trace to file...\n");
  gen.Finalize("instruction_heavy_trace.pftrace");

  // Print statistics
  auto counts = gen.GetEventCountByType();
  printf("\nTrace Statistics:\n");
  printf("  Instructions: %zu\n", counts["INST"]);
  printf("  Memory:       %zu\n", counts["MEM"]);
  printf("  Interrupts:   %zu\n", counts["INT"]);
  printf("  Counters:     %zu\n", counts["CTR"]);
  printf("  Total:        %zu\n", gen.GetEventCount());
  printf("  Duration:     100,000 cycles @ 1 GHz = 100 µs\n");

  printf("\nTrace generation complete!\n");
  printf("Output: instruction_heavy_trace.pftrace\n");
  printf("Expected: 4 tracks (Core 0-3) with high-frequency instructions\n");
  printf("View in Perfetto UI: https://ui.perfetto.dev\n");

  return 0;
}

