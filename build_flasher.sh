#!/usr/bin/env bash
# Copies compiled firmware binaries to flasher/firmware/
# Run this after: idf.py build

set -e

BUILD="build"
OUT="flasher/firmware"

if [ ! -d "$BUILD" ]; then
  echo "ERROR: '$BUILD/' not found. Run 'idf.py build' first."
  exit 1
fi

mkdir -p "$OUT"

cp "$BUILD/bootloader/bootloader.bin"               "$OUT/bootloader.bin"
cp "$BUILD/partition_table/partition-table.bin"     "$OUT/partition-table.bin"

# App binary (project is named 'minimal' in CMakeLists)
if [ -f "$BUILD/minimal.bin" ]; then
  cp "$BUILD/minimal.bin" "$OUT/robot_clock.bin"
else
  echo "ERROR: App binary not found in $BUILD/"
  exit 1
fi

echo "✅ Firmware copied to $OUT/"
echo ""
echo "Serve the flasher:"
echo "  python -m http.server 8080 --directory flasher"
echo "  → Open http://localhost:8080 in Chrome/Edge"
