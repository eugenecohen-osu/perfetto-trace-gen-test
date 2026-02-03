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
echo "[1/3] Generating build files with GN..."
mkdir -p "$OUTPUT_DIR"

# Configure GN to use system clang
./tools/gn gen --check "$OUTPUT_DIR" \
    --args='cc="clang" cxx="clang++" ar="ar" strip="strip"'
echo "✓ Build files generated"
echo ""

# Step 2: Build SDK and core targets
echo "[2/3] Building Perfetto targets with Ninja..."
echo "Building: perfetto (SDK), trace_processor_shell, perfetto_unittests"
./tools/ninja -C "$OUTPUT_DIR" perfetto trace_processor_shell perfetto_unittests
echo "✓ Targets built successfully"
echo ""

# Step 3: Verify SDK files
echo "[3/3] Verifying SDK files..."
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

