#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
SRC="$ROOT/engine/vulkan"
BUILD="$ROOT/build/renderer-vulkan"
mkdir -p "$BUILD"
for tool in g++ glslangValidator; do
  command -v "$tool" >/dev/null 2>&1 || { echo "Falta $tool; instala base-devel y glslang."; exit 1; }
done
glslangValidator -V --target-env vulkan1.2 "$SRC/rt.comp" -o "$BUILD/rt.spv"
g++ -std=c++17 -O2 "$SRC/main.cpp" -o "$BUILD/glados-rtx" -lglfw -lvulkan
cd "$BUILD"
exec ./glados-rtx
