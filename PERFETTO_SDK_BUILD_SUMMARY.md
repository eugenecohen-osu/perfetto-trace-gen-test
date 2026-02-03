# Perfetto SDK Build Summary

## Build Status: ✅ SUCCESS

Successfully built Perfetto with shared library support and integrated SDK into parent project.

---

## Build Configuration

### Compiler
- **System**: clang (LLVM)
- **Path**: `/usr/bin/clang`
- **Version**: GCC-compatible (ARM64/aarch64 target)

### Build System
- **Primary**: GN (meta-build generator)
- **Secondary**: Ninja (build executor)
- **Perfetto Location**: `/home/eugene/git/gtp2/perfetto/`

### Build Arguments
```
cc="clang" cxx="clang++" ar="ar" strip="strip"
```

**Key GN Arguments (Perfetto Defaults)**:
- `enable_perfetto_platform_services = true` (enables shared library build)
- `monolithic_binaries = false` (allows component build)

---

## Build Output Artifacts

### SDK Files
**Location**: `/home/eugene/git/gtp2/sdk/`

| File | Size | Purpose |
|------|------|---------|
| `perfetto.h` | 7.5 MB | Amalgamated Perfetto SDK header |
| `perfetto.cc` | 2.7 MB | Amalgamated Perfetto SDK implementation |
| `lib/libperfetto.so` | 56 MB | Shared library (ARM64 aarch64) |

### Build Outputs
**Location**: `/home/eugene/git/gtp2/perfetto/out/linux-x64/`

| Target | Purpose |
|--------|---------|
| `libperfetto.so` | Shared library (unstripped, debug symbols) |
| `stripped/libperfetto.so` | Stripped shared library |
| `trace_processor_shell` | Perfetto trace analysis tool |
| `perfetto_unittests` | Test suite |

---

## Library Details

### libperfetto.so

**ELF Metadata**:
```
Format: 64-bit LSB shared object
Architecture: ARM aarch64
Linkage: Dynamically linked
Debug Info: Included (not stripped)
```

**Dependencies**:
```
libm.so.6 (math library)
libgcc_s.so.1 (GCC support library)
libc.so.6 (C standard library)
```

**Size**: 56 MB (unstripped), ~16 MB (stripped version also available)

---

## Build Script

**File**: `/home/eugene/git/gtp2/build_perfetto.sh`

### Steps

1. **[0/4] Check build dependencies**
   - Installs minimal build tools
   - Does NOT install ARM cross-compiler (uses system clang)

2. **[1/4] Generate build files**
   - Invokes `./tools/gn gen` with GN arguments
   - Generates Ninja build rules in `out/linux-x64/`

3. **[2/4] Build Ninja targets**
   - Compiles `libperfetto` (shared library)
   - Compiles `trace_processor_shell` (analysis tool)
   - Compiles `perfetto_unittests` (unit tests)

4. **[3.5] Locate and copy libraries**
   - Searches `out/linux-x64/` for libperfetto.*.so/*.a files
   - Copies to `/home/eugene/git/gtp2/sdk/lib/`

5. **[4/4] Copy SDK to parent project**
   - Copies `perfetto.h` and `perfetto.cc` to `/home/eugene/git/gtp2/sdk/`

### Usage

```bash
# Run full build
/bin/bash /home/eugene/git/gtp2/build_perfetto.sh

# Output directory (can be overridden)
OUT=/custom/path /bin/bash /home/eugene/git/gtp2/build_perfetto.sh
```

---

## Important Notes

### GN Arguments
- **FIXED**: Removed invalid `is_component_build=true` argument
- **REASON**: This argument does not exist in Perfetto's GN system
- **ACTUAL MECHANISM**: Perfetto enables shared libraries by default via:
  - `enable_perfetto_platform_services = true`
  - `monolithic_binaries = false`

### Clean Builds
- First build performs full compilation (~5-10 minutes)
- Subsequent runs with unchanged config are incremental
- To force clean rebuild: `rm -rf /home/eugene/git/gtp2/perfetto/out/linux-x64/`

### Compiler Choice
- System clang was chosen because:
  - ARM Fast Models provide host tools (may be cross-platform)
  - System clang is readily available on Linux
  - No custom ARM toolchain compilation needed
  - Perfetto supports clang for cross-compilation

### Multi-Library Output
The script copies both versions when available:
- `stripped/libperfetto.so` - Smaller, no debug symbols
- `libperfetto.so` - Larger, includes debug symbols (preferred for development)

---

## Integration with ARM Fast Models

The Perfetto SDK is now ready to integrate with the ARM Fast Models MTI plugin system:

1. **Headers**: Use `#include "perfetto.h"` in plugin code
2. **Linking**: Link against `/home/eugene/git/gtp2/sdk/lib/libperfetto.so`
3. **Tracing API**: Use Perfetto's TrackEvent API for high-performance event emission

---

## Troubleshooting

### Build Fails: "No GN version specified"
- Run: `python3 /home/eugene/git/gtp2/perfetto/tools/install-build-deps --no-toolchain`

### Build Fails: "clang not found"
- Install: `sudo apt-get install clang`

### Library Not Found
- Check build output: `ls -l /home/eugene/git/gtp2/perfetto/out/linux-x64/libperfetto.so`
- Verify no build errors in full script output

### Stale Incremental Build
- Clean and rebuild: `rm -rf /home/eugene/git/gtp2/perfetto/out/linux-x64/`

---

## Next Steps

1. **Test the shared library**:
   ```bash
   /home/eugene/git/gtp2/perfetto/out/linux-x64/perfetto_unittests
   ```

2. **Integrate with ARM Fast Models**:
   - Create MTI plugin using `#include "perfetto.h"` and `/home/eugene/git/gtp2/sdk/lib/libperfetto.so`
   - Reference: `ARM/FastModelsPortfolio_11.30/examples/MTI/SimpleTrace/`

3. **Verify trace generation**:
   - Use `trace_processor_shell` to validate generated traces

---

## Files Modified

- `/home/eugene/git/gtp2/build_perfetto.sh` - Fixed GN arguments, updated build targets
