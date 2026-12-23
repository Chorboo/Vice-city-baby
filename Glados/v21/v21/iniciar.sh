#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"
if ! command -v npm >/dev/null 2>&1; then
  echo "Instala Node.js y npm: sudo pacman -S --needed nodejs npm"
  exit 1
fi
if [[ ! -d node_modules ]]; then npm install; fi
npm start
