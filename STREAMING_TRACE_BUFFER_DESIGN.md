# Streaming Trace Buffer Design

## Problem

Current implementation:
- Buffers 20M events in memory during simulation
- At end, calls `ReadTraceBlocking()` which reads entire trace into RAM
- Writes all data to disk at once
- **Issue**: For very large traces, `ReadTraceBlocking()` can exceed available memory

## Goal

Implement streaming write with incremental flushing:
1. Buffer trace data in 10MB RAM buffer
2. When buffer reaches 80% capacity (8MB), flush to disk
3. Reset buffer and continue
4. No data loss - block simulation if buffer overflow would occur
5. Trace file is valid and complete even if writing is interrupted

## Architecture

### Old Flow
```
MTI Events 
    ↓
BufferedEvent vector (in-memory)
    ↓
EmitBufferedEvents() (at finalization)
    ↓
TRACE_EVENT_INSTANT → Perfetto session
    ↓
ReadTraceBlocking() (entire trace to RAM)
    ↓
Write to disk (all at once)
```

### New Flow
```
MTI Events 
    ↓
BufferEvent() → immediately serialize to Perfetto proto packets
    ↓
Write packets to PerfettoTraceBuffer (10MB buffer)
    ↓
If buffer >= 80% → Flush to disk, reset buffer
    ↓
Continue buffering next batch
    ↓
At end: Flush remaining data, close file
```

## Implementation Strategy

### Phase 1: Direct Packet Serialization
1. Modify `BufferEvent()` to:
   - Skip the `event_buffer_` vector
   - Directly serialize to Perfetto `TracePacket` protobuf
   - Call `WritePacketToBuffer()` with the serialized data

2. Create new method `WritePacketToBuffer()`:
   - Get serialized proto bytes
   - Write to `trace_buf_`
   - Check `IsHighWaterMarkReached()`
   - If yes, call `trace_buf_->Flush()`
   - If flush fails, block/retry until space available

3. Modify `PerfettoTraceBuffer::Write()`:
   - Auto-flush when buffer >= high_water_mark
   - Return false only on unrecoverable errors
   - Handle case where single write > buffer size (requires splitting)

### Phase 2: Remove End-of-Simulation Bulk Write
1. Modify `WriteTraceFile()`:
   - Don't call `ReadTraceBlocking()` (which reads all data to RAM)
   - Instead, just finalize the file (close any open handles)
   - The data is already written incrementally by this point

2. The trace file at disk already contains complete trace data

## Benefits

1. **Memory Bounded**: Max RAM usage is 10MB (buffer) + modest overhead for packet creation
2. **Streaming**: Data starts writing to disk immediately, not at end
3. **Lossless**: High-water mark ensures no event loss
4. **Scalable**: Can generate traces of any size, limited only by disk space
5. **Real-time**: Can monitor trace file while simulation is still running

## Risks & Mitigations

| Risk | Mitigation |
|------|-----------|
| File corruption if process crashes | Use sync/fsync after each flush |
| Backpressure if disk is slow | Block simulation (acceptable for correctness) |
| Packet serialization overhead | Profile and optimize if needed |
| Fragmented proto data | Ensure proper packet boundaries in file |

## Packet Format

Each packet written to disk is:
```
[varint size] [TracePacket proto bytes]
```

This matches Perfetto's standard protobuf streaming format compatible with trace processors.

## Testing Strategy

1. Generate small trace (100K events)
   - Verify file is complete and readable by trace processor
   
2. Generate medium trace (5M events)  
   - Verify multiple flushes occurred
   - Check file size ≈ 5M events × avg packet size
   
3. Generate large trace (100M+ events)
   - Verify memory stayed bounded to ~10MB buffer
   - Monitor disk writes and flush count
   - Verify final file is readable

