#include "trace_generator.h"
#include "trace_validator.h"

#include <cstdio>

// Simple test: Generate a basic instruction trace
// Expected output: simple_instruction_trace.pftrace
int main() {
  printf("=== Simple Instruction Trace Test ===\n");

  // Configuration: 1 GHz, single core
  TimebaseConfig config = TimebaseConfig::FrequencyGHz(1.0);
  config.num_cores = 1;
  config.trace_duration_cycles = 10'000;

  TraceGenerator gen(config);
  gen.SetTraceCategory("arm.fastmodels");

  // Generate simple instruction sequence
  printf("Generating 10,000 instruction events...\n");
  for (uint64_t cycle = 0; cycle < 10'000; ++cycle) {
    uint64_t pc = 0x80000000 + (cycle * 4) % 0x10000;
    gen.AddInstruction(cycle, pc, 0, "instruction");
  }

  // Finalize and write
  printf("Writing trace to file...\n");
  gen.Finalize("simple_instruction_trace.pftrace");

  // Print statistics
  auto counts = gen.GetEventCountByType();
  printf("\nTrace Statistics:\n");
  printf("  Instructions: %zu\n", counts["INST"]);
  printf("  Memory:       %zu\n", counts["MEM"]);
  printf("  Interrupts:   %zu\n", counts["INT"]);
  printf("  Counters:     %zu\n", counts["CTR"]);
  printf("  Total:        %zu\n", gen.GetEventCount());

  printf("\nTrace generation complete!\n");
  printf("Output: simple_instruction_trace.pftrace\n");
  printf("View in Perfetto UI: https://ui.perfetto.dev\n");

  return 0;
}

