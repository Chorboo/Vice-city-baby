# Glados Vulkan RT backend

This is the native renderer boundary for the migration away from WebGL. It is
deliberately independent of `resources/app/runtime.js`: the editor can continue
to load scenes while this backend is integrated through a native IPC/SDL window
bridge.

## Build and run on Linux

Requirements:

- Vulkan 1.2+ loader and headers.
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
