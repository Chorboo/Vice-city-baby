#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$ROOT/../.." && pwd)"
SRC="$REPO/Glados/v17/glados-rtx"
BUILD="$ROOT/build"
mkdir -p "$BUILD"
for f in main.cpp rt.comp compilar.sh; do
  if [[ ! -f "$SRC/$f" ]]; then echo "No se encuentra $SRC/$f"; exit 1; fi
done
if [[ ! -x "$BUILD/glados-rtx" || "$SRC/main.cpp" -nt "$BUILD/glados-rtx" || "$SRC/rt.comp" -nt "$BUILD/glados-rtx" ]]; then
  echo "Compilando renderer Vulkan v17..."
  (cd "$SRC" && glslangValidator -V --target-env vulkan1.2 rt.comp -o "$BUILD/rt.spv" && g++ -std=c++17 -O2 main.cpp -o "$BUILD/glados-rtx" -lglfw -lvulkan)
fi
export GLADOS_RENDERER="$BUILD/glados-rtx"
export GLADOS_PROJECT="$BUILD/escena.proyecto.json"
python "$ROOT/bridge.py"
