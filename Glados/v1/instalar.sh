#!/usr/bin/env bash
# Compila e instala Glados Engine en ~/.local (menú de aplicaciones + icono).
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD="$DIR/build"
PREFIJO="${1:-$HOME/.local}"

cmake -S "$DIR" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD" -j"$(nproc 2>/dev/null || echo 2)"
cmake --install "$BUILD" --prefix "$PREFIJO"

if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -q -t "$PREFIJO/share/icons/hicolor" 2>/dev/null || true
fi

echo
echo "Instalado en: $PREFIJO/bin/glados-engine"
echo "Lanzador:     $PREFIJO/share/applications/com.glados.Motor3D.desktop"

case ":$PATH:" in
    *":$PREFIJO/bin:"*) ;;
    *)
        echo
        echo "Aviso: $PREFIJO/bin no está en tu PATH."
        echo "Añádelo a ~/.bashrc o ~/.zshrc:  export PATH=\"$PREFIJO/bin:\$PATH\""
        ;;
esac
