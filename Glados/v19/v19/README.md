# Glados Engine v19 — native renderer bridge

This milestone connects the v18 scene editor to the existing v17 Vulkan/RTX executable through a local Python bridge. The renderer runs in its own GLFW window (not embedded in the browser yet); the editor writes the exact JSON project consumed by the native renderer and launches it on request.

## Run on CachyOS
Install dependencies:
```sh
sudo pacman -S --needed python glfw vulkan-headers vulkan-icd-loader glslang base-devel
```
From the repository root:
```sh
cd Glados/v19
./iniciar.sh
```
Open http://127.0.0.1:8765/editor/. The bridge serves the editor, receives scene saves and launches the v17 native renderer. Build output is in `Glados/v19/build/`.

## Notes
- This is a local-only development server bound to 127.0.0.1. Do not expose it to a network.
- The Vulkan renderer opens as a separate native window. Embedding a GLFW surface into Electron/Chromium requires a renderer/windowing refactor and is a later milestone.
- The scene schema stays compatible with v17. See `LIMITATIONS.md` in v18.
- RTX availability is decided by Vulkan device capabilities at runtime. DLSS is not included.
