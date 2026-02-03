#include "trace_generator.h"
#include "trace_validator.h"

#include <cstdio>

// Test: Interrupt handling scenario
// Pattern: Normal execution interrupted by IRQ handler
// Expected: Slice events wrapping interrupt handler, with instructions
//           shown within the handler slice
int main() {
  printf("=== Interrupt Handling Scenario Test ===\n");

  // Configuration: 1 GHz, single core
  TimebaseConfig config = TimebaseConfig::FrequencyGHz(1.0);
  config.num_cores = 1;
  config.trace_duration_cycles = 2'000;

  TraceGenerator gen(config);
  gen.SetTraceCategory("arm.fastmodels");

  printf("Generating interrupt scenario with normal execution and handler...\n");

  // Phase 1: Normal execution (0-999)
  for (uint64_t cycle = 0; cycle < 1'000; ++cycle) {
    uint64_t pc = 0x80000000 + (cycle * 4) % 0x1000;
    gen.AddInstruction(cycle, pc, 0);
  }

  // Phase 2: Interrupt service routine (1000-1100)
  // Use AddInterrupt to create SLICE_BEGIN/END pair
  gen.AddInterrupt(1'000, 1'100, 5, "IRQ5_Handler");

  // Instructions within the interrupt handler (different PC range)
  for (uint64_t cycle = 1'000; cycle <= 1'100; ++cycle) {
    uint64_t pc = 0xFFFFF000 + ((cycle - 1'000) * 4) % 0x100;
    gen.AddInstruction(cycle, pc, 0);
  }

  // Phase 3: Resume normal execution (1101-2000)
  for (uint64_t cycle = 1'101; cycle < 2'000; ++cycle) {
    uint64_t pc = 0x80000000 + (cycle * 4) % 0x1000;
    gen.AddInstruction(cycle, pc, 0);
  }

  // Finalize and write
  printf("Writing trace to file...\n");
  gen.Finalize("interrupt_handling_trace.pftrace");

  // Print statistics
  auto counts = gen.GetEventCountByType();
  printf("\nTrace Statistics:\n");
  printf("  Instructions: %zu\n", counts["INST"]);
  printf("  Interrupts:   %zu (as BEGIN/END pairs)\n", counts["INT"]);
  printf("  Total:        %zu\n", gen.GetEventCount());
  printf("  Duration:     2,000 cycles @ 1 GHz = 2 µs\n");

  printf("\nInterrupt Summary:\n");
  printf("  Cycles 0-999:     Normal execution (PC: 0x80000000)\n");
  printf("  Cycles 1000-1100: IRQ5 handler (PC: 0xFFFFF000)\n");
  printf("  Cycles 1101-2000: Resume normal execution\n");

  printf("\nTrace generation complete!\n");
  printf("Output: interrupt_handling_trace.pftrace\n");
  printf("Expected: Timeline showing interrupt slice wrapping handler code\n");
  printf("View in Perfetto UI: https://ui.perfetto.dev\n");

  return 0;
}

