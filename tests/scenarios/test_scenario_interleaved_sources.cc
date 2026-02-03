#include "trace_generator.h"
#include "trace_validator.h"

#include <cstdio>

// Test: Interleaved multi-source events
// Pattern: INST, MEM, INT, and CTR events all interleaved over time
// Expected: Mixed event types properly time-ordered and visualized
int main() {
  printf("=== Interleaved Multi-Source Scenario Test ===\n");

  // Configuration: 2 GHz, single core
  TimebaseConfig config = TimebaseConfig::FrequencyGHz(2.0);
  config.num_cores = 1;
  config.trace_duration_cycles = 10'000;

  TraceGenerator gen(config);
  gen.SetTraceCategory("arm.fastmodels");

  printf("Generating interleaved multi-source trace...\n");
  printf("  INST: Every cycle\n");
  printf("  MEM:  Every 5 cycles (alternating read/write)\n");
  printf("  INT:  Slices at cycles 2000-2100 and 5000-5200\n");
  printf("  CTR:  Every 100 cycles\n");

  // Generate all event types with different frequencies
  for (uint64_t cycle = 0; cycle < 10'000; ++cycle) {
    // INST: Every cycle
    uint64_t pc = 0x80000000 + (cycle * 4) % 0x10000;
    gen.AddInstruction(cycle, pc, 0);

    // MEM: Every 5 cycles
    if (cycle % 5 == 0) {
      uint64_t addr = 0xA0000000 + (cycle * 8) % 0x10000;
      bool is_read = (cycle / 5) % 2 == 0;
      gen.AddMemoryAccess(cycle, addr, 8, is_read, 0);
    }

    // CTR: Every 100 cycles (IPC sample)
    if (cycle % 100 == 0 && cycle > 0) {
      uint64_t ipc = 1 + (cycle / 100) % 4;
      gen.AddCounter(cycle, ipc, "ipc");
    }

    // Progress
    if (cycle % 2'000 == 0 && cycle > 0) {
      printf("  %lu/10000 cycles processed...\n", cycle);
    }
  }

  // INT: Interrupt slices at specific cycles
  gen.AddInterrupt(2'000, 2'100, 5, "IRQ5_TxComplete");
  gen.AddInterrupt(5'000, 5'200, 3, "IRQ3_PeriodicTimer");

  // Finalize and write
  printf("Writing trace to file...\n");
  gen.Finalize("interleaved_sources_trace.pftrace");

  // Print statistics
  auto counts = gen.GetEventCountByType();
  printf("\nTrace Statistics:\n");
  printf("  Instructions: %zu\n", counts["INST"]);
  printf("  Memory:       %zu\n", counts["MEM"]);
  printf("  Interrupts:   %zu (as BEGIN/END pairs)\n", counts["INT"]);
  printf("  Counters:     %zu\n", counts["CTR"]);
  printf("  Total:        %zu\n", gen.GetEventCount());
  printf("  Duration:     10,000 cycles @ 2 GHz = 5 µs\n");

  printf("\nInterleaving Summary:\n");
  printf("  Cycle 2000-2100:   IRQ5 handler (TxComplete interrupt)\n");
  printf("  Cycle 5000-5200:   IRQ3 handler (PeriodicTimer interrupt)\n");
  printf("  Every 100 cycles:  IPC counter sample\n");
  printf("  Every 5 cycles:    Memory load/store alternating\n");
  printf("  Every cycle:       Instruction execution\n");

  printf("\nTrace generation complete!\n");
  printf("Output: interleaved_sources_trace.pftrace\n");
  printf("Expected: Complex timeline with multiple event types interleaved\n");
  printf("View in Perfetto UI: https://ui.perfetto.dev\n");

  return 0;
}

