#!/usr/bin/env bash
# Compila (si hace falta) y ejecuta Glados Engine.
# Uso: ./ejecutar.sh [carpeta-del-proyecto | proyecto.glad]
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD="$DIR/build"
BIN="$BUILD/glados-engine"

if ! command -v cmake >/dev/null 2>&1; then
    echo "Error: falta cmake. Instálalo con tu gestor de paquetes." >&2
    exit 1
fi

for modulo in gtk4 epoxy json-glib-1.0; do
    if ! pkg-config --exists "$modulo"; then
        echo "Error: falta la dependencia '$modulo' (pkg-config no la encuentra)." >&2
        echo "Debian/Ubuntu: sudo apt install build-essential cmake pkg-config libgtk-4-dev libepoxy-dev libjson-glib-dev" >&2
        echo "Arch:          sudo pacman -S base-devel cmake pkgconf gtk4 libepoxy json-glib" >&2
        exit 1
    fi
done

# En Hyprland, muchas configuraciones aplican opacidad a las ventanas
# (active_opacity/inactive_opacity). Añadimos una regla en tiempo de ejecución
# para que el editor se vea completamente opaco al lanzarlo desde aquí.
quitar_opacidad_hyprland() {
    if [[ -z "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]] || ! command -v hyprctl >/dev/null 2>&1; then
        return 0
    fi

    # Hyprland reciente con configuración en Lua (hl.*): regla vía eval.
    # Si falla, probamos la sintaxis clásica de windowrule/windowrulev2.
    if hyprctl eval 'hl.window_rule({ match = { class = "^com\\.glados\\.Motor3D$" }, opacity = "1.0 override" })' >/dev/null 2>&1; then
        return 0
    fi
    hyprctl keyword windowrule "opacity 1.0 override, class:^(com\\.glados\\.Motor3D)$" >/dev/null 2>&1 || \
    hyprctl keyword windowrulev2 "opacity 1.0 override, class:^(com\\.glados\\.Motor3D)$" >/dev/null 2>&1 || true
}

if [[ ! -f "$BUILD/CMakeCache.txt" ]]; then
    echo "Configurando por primera vez…"
    cmake -S "$DIR" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release
fi

# Compilación incremental: solo recompila si algo cambió.
cmake --build "$BUILD" -j"$(nproc 2>/dev/null || echo 2)"

quitar_opacidad_hyprland

exec "$BIN" "$@"
