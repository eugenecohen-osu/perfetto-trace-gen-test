#!/bin/bash
# Build script for Perfetto SDK generation using system clang
# This script builds Perfetto with the system-installed clang compiler

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PERFETTO_DIR="$SCRIPT_DIR/perfetto"

# Determine output directory
if [ -n "$OUT" ]; then
    OUTPUT_DIR="$OUT"
else
    OUTPUT_DIR="$PERFETTO_DIR/out/linux-x64"
fi

echo "=========================================="
echo "Perfetto Build Script (GN/Ninja + System Clang)"
echo "=========================================="
echo "Perfetto directory: $PERFETTO_DIR"
echo "Output directory: $OUTPUT_DIR"
echo "Compiler: $(which clang)"
echo ""

# Change to perfetto directory
cd "$PERFETTO_DIR"

# Step 0: Install minimal build dependencies (no toolchain)
echo "[0/3] Checking build dependencies..."
python3 tools/install-build-deps --no-toolchain 2>&1 | tail -20
echo "✓ Build dependencies checked"
echo ""

# Step 1: Generate build files with GN using system clang
echo "[1/4] Generating build files with GN..."
mkdir -p "$OUTPUT_DIR"

# Configure GN to use system clang
# Key args:
#   - is_release=true: Release build with optimizations
#   - perfetto_enable_git_rev=false: Skip git rev (not available in all environments)
#   - enable_perfetto_trace_processor_json=true: Enable JSON support
# NOTE: By default, component=true creates separate .so files per component.
# We build as static components and link them into a single shared library below.
./tools/gn gen --check "$OUTPUT_DIR" \
    --args='is_release=true cc="clang" cxx="clang++" ar="ar" strip="strip" perfetto_enable_git_rev=false'
echo "✓ Build files generated"
echo ""

# Step 2: Build SDK and core targets
echo "[2/4] Building Perfetto targets with Ninja..."
echo "Building: trace_processor_shell, perfetto_unittests, and core libraries"
./tools/ninja -C "$OUTPUT_DIR" trace_processor_shell perfetto_unittests
echo "✓ Targets built successfully"
echo ""

# Step 3: Verify SDK files
echo "[3/4] Verifying SDK files..."
SDK_DIR="$PERFETTO_DIR/sdk"

# Check for key SDK files
SDK_FILES=(
    "perfetto.h"
    "CMakeLists.txt"
)

echo "SDK directory: $SDK_DIR"
for file in "${SDK_FILES[@]}"; do
    if [ -f "$SDK_DIR/$file" ]; then
        echo "✓ Found: $file"
    else
        echo "⚠ Note: $file (SDK may be generated on-demand)"
    fi
done

# Locate built perfetto libraries (shared/static) and copy them into parent SDK lib dir
echo ""
echo "[3.5] Creating monolithic Perfetto library from SDK source..."
PARENT_SDK_LIB_DIR="$SCRIPT_DIR/sdk/lib"
mkdir -p "$PARENT_SDK_LIB_DIR"

# Build a monolithic shared library by compiling perfetto.cc with all symbols
# This ensures all Track Event and Tracing symbols are available for linking
if [ -f "$SDK_DIR/perfetto.cc" ] && [ -f "$SDK_DIR/perfetto.h" ]; then
    echo "Compiling monolithic libperfetto.so from perfetto.cc..."
    
    # Compile perfetto.cc as a shared library with all symbols
    clang++ \
        -shared \
        -fPIC \
        -O2 \
        -DNDEBUG \
        -I"$PERFETTO_DIR/sdk" \
        -I"$PERFETTO_DIR/include" \
        -I"$PERFETTO_DIR" \
        -std=c++17 \
        -pthread \
        -Wl,--no-undefined \
        "$SDK_DIR/perfetto.cc" \
        -o "$PARENT_SDK_LIB_DIR/libperfetto.so"
    
    if [ -f "$PARENT_SDK_LIB_DIR/libperfetto.so" ]; then
        echo "✓ Monolithic libperfetto.so created successfully"
        ls -lh "$PARENT_SDK_LIB_DIR/libperfetto.so"
    else
        echo "✗ Failed to create libperfetto.so"
        exit 1
    fi
else
    echo "✗ SDK source files not found (perfetto.cc or perfetto.h)"
    exit 1
fi

# Step 4: Copy SDK to parent project
echo ""
echo "[4/4] Copying SDK to parent project..."
PARENT_SDK_DIR="$SCRIPT_DIR/sdk"
mkdir -p "$PARENT_SDK_DIR"

if [ -f "$SDK_DIR/perfetto.h" ] && [ -f "$SDK_DIR/perfetto.cc" ]; then
    cp -v "$SDK_DIR/perfetto.h" "$PARENT_SDK_DIR/"
    cp -v "$SDK_DIR/perfetto.cc" "$PARENT_SDK_DIR/"
    echo "✓ SDK files copied to $PARENT_SDK_DIR"
else
    echo "⚠ Warning: SDK files not found - SDK may require separate generation step"
fi

echo ""
echo "=========================================="
echo "Build Complete!"
echo "=========================================="
echo ""
echo "Output artifacts:"
echo "  Binary outputs: $OUTPUT_DIR"
echo "  Perfetto SDK headers: $SDK_DIR"
echo "  Parent project SDK: $PARENT_SDK_DIR"
echo "  Trace processor: $OUTPUT_DIR/trace_processor_shell"
echo "  Unittests: $OUTPUT_DIR/perfetto_unittests"
echo ""
echo "Next steps:"
echo "  1. Run tests: $OUTPUT_DIR/perfetto_unittests"
echo "  2. Use trace processor: $OUTPUT_DIR/trace_processor_shell <trace.pftrace>"
echo "  3. Use SDK: Files are in $PARENT_SDK_DIR (or copy to your project)"
echo ""

