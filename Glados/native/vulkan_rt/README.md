# Glados Vulkan RT backend

## Linux snapshot variants

Build the default target without SDKs for native, `--scale-75` and `--scale-50`.
The editor uses two optional builds alongside this one. Both use the same
SPIR-V shaders. For static snapshots, motion is zero; depth is projected
from the primary hit and jitter changes per frame. Neither path interpolates
frames or handles a moving camera.

* `-DGLADOS_DLSS_SDK=$HOME/.local/share/glados/dlss` uses NVIDIA/DLSS
  revision `9981c6350dc58c0ce21f024fd65e31e851c31689` (Linux x86_64 release).
  Install `glados_vkrt` and `shaders/` under that SDK root for local use only.
  Keep the NVIDIA SDK and this build out of the distribution.
* FSR 3.1.4 uses [FidelityFX-SDK-Linux](https://github.com/ychwch/FidelityFX-SDK-Linux/tree/2c90b7f4b877b97e5779aa4d09d338c1e29cb75c).
  Configure its `sdk` directory with `-DFFX_API_BACKEND=VK_X64 -DFFX_FSR3UPSCALER=ON
  -DFFX_SPD=ON -DFFX_AUTO_COMPILE_SHADERS=ON -DCMAKE_BUILD_TYPE=Release`.
  Build it, then configure this project in a separate build directory with
  `-DGLADOS_FFX_SDK=/path/to/sdk -DGLADOS_FFX_LIB=/path/to/build/src/backends/vk/libffx_backend_vk_x64.so`.
  Install the executable as `native/glados_fsr` alongside the built `.so`,
  the FidelityFX license and `shaders/`. Run `python3 tests/vulkan.py` from
  the project root to exercise the installed variants.

Herramientas → Vista RTX sends a perspective snapshot over stdin (`--mesh`).
The interactive viewport and exports still use WebGL. The snapshot uses a
fixed camera-space light, flat normals, opaque triangles, base color and
reflectivity. It omits textures, instanced submeshes and editor helpers.
Close with Esc. `--mesh --test` submits five frames in a hidden window.
The stdin format is little-endian float32: triangle count (1–1,000,000),
samples, temporal flag, focal length, shadows flag, bounces, maximum distance;
then nine position components, RGB24 as a number and reflectivity per face.

## Build and run on Linux

Requirements:

- Vulkan 1.3+ loader and headers.
- NVIDIA driver exposing `VK_KHR_acceleration_structure` and
  `VK_KHR_ray_tracing_pipeline`.
- GLFW 3.
- `glslangValidator`.

```bash
cmake -S native/vulkan_rt -B /tmp/glados-vkrt-build -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/glados-vkrt-build -j
/tmp/glados-vkrt-build/glados_vkrt
```

The sample creates a Vulkan window, selects the RTX device, builds one BLAS and
one TLAS, executes a ray-generation/miss/closest-hit/any-hit pipeline, applies
temporal accumulation and presents the storage image.

Expected result: a window titled `Glados - Vulkan RT` with a blue triangle on a
blue background. The process must print
`Glados Vulkan RT GPU: NVIDIA GeForce RTX 2060`.

For a quick validation run without manually closing the window:

```bash
timeout 10s /tmp/glados-vkrt-build/glados_vkrt
echo $? # 124 means it was intentionally stopped after running
```

For the in-tree build directory:

```bash
cmake -S native/vulkan_rt -B native/vulkan_rt/build -DCMAKE_BUILD_TYPE=Release
cmake --build native/vulkan_rt/build -j"$(nproc)"
native/vulkan_rt/build/glados_vkrt
```

## Backend boundary

`RtRenderer.hpp` is the contract that the editor bridge must use:

- `Mesh` contains interleaved position/normal/UV vertices and 32-bit indices.
- `Instance` contains a row-major 3x4 transform and a mesh index.
- `uploadScene()` rebuilds BLAS/TLAS.
- `updateInstanceTransforms()` is the future per-frame TLAS update path.
- `drawFrame()` owns command recording, barriers, ray dispatch and presentation.

No Three.js, DOM or WebGL type crosses this boundary.

## RTX 2060 policy

The target has 6 GB VRAM, so the initial policy is:

- one ray per pixel;
- temporal accumulation instead of immediately increasing rays per pixel;
- `R16G16B16A16_SFLOAT` output/history images;
- BLASes use fast-trace flags; dynamic meshes can opt into update flags;
- `maxPipelineRayRecursionDepth = 1`;
- no bindless texture array or full-scene duplication yet.

The temporal shader currently blends 1/16 of the current sample with history.
Before shipping it, add motion-vector/depth rejection to avoid ghosting during
camera and object movement.

## Editor bridge

The packaged Electron shell now starts `resources/app/native/glados_vkrt`
automatically when the binary exists. The editor sends its serialized scene
through a Unix socket in the Electron user-data directory. The native preview
rebuilds simple box geometry for the received objects and renders it with the
same BLAS/TLAS path.

This is the first usable migration stage: the existing Electron panels remain
available and the Vulkan preview is a native window. The final Wayland stage
will replace the HTML viewport with a shared Vulkan surface; Wayland does not
support the X11 child-window trick reliably, so it must be implemented as a
proper compositor/IPC surface rather than pretending that a GLFW window is an
HTML canvas.

## Integration assumptions to confirm

1. **Platform/window:** this skeleton uses GLFW and Vulkan directly. For the
   Electron editor, choose one integration:
   - a native child window embedded through a platform handle; or
   - a separate renderer process with shared scene IPC.
2. **Coordinate system:** the contract assumes right-handed coordinates, +Y up,
   and row-major affine transforms. Existing Glados objects currently use
   `{x,y,z}` plus Euler rotation and scale, so the bridge must produce matrices.
3. **Geometry:** the bridge must triangulate GLB/FBX/OBJ data and provide a
   stable material/texture ID per primitive. The current sample has no texture
   descriptors yet.
4. **Dynamic objects:** transforms should be updated in a persistent staging
   ring and the TLAS rebuilt with `ALLOW_UPDATE`; topology changes require a
   BLAS rebuild.
5. **Lighting/materials:** the shaders contain a minimal direct-light example.
   The production path needs a GPU material buffer, environment map and shadow
   rays.

The old WebGL renderer is not deleted until this native bridge has replaced the
editor viewport and exported-game bootstrap; deleting it now would leave the
Electron UI without a renderer.
