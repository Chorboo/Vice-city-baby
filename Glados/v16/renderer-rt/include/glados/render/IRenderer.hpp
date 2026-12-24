// Interfaz limpia del renderizador. Todo el motor (juego, editor, física) habla
// SOLO con esta interfaz; el backend Vulkan KHR_ray_tracing vive aislado detrás.
#pragma once

#include "Types.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>

namespace glados::render {

enum class WindowSystem : uint8_t {
    None,     // sin ventana: modo offscreen (no presenta)
    Win32,    // display = nullptr, handle = HWND
    Xlib,     // display = Display*, handle = Window (pasado como uintptr_t)
    Xcb,      // display = xcb_connection_t*, handle = xcb_window_t (uintptr_t)
    Wayland   // display = wl_display*, handle = wl_surface*
};

// Ventana nativa ya creada por el anfitrión (Electron, GLFW, Win32...).
struct NativeWindow {
    WindowSystem system = WindowSystem::None;
    void* display = nullptr;
    void* handle = nullptr;
};

enum class RendererBackend : uint8_t { VulkanRayTracing };

struct RendererInitDesc {
    NativeWindow window;
    uint32_t windowWidth = 1280;
    uint32_t windowHeight = 720;
    // Escala de resolución interna (0.25..1.0). En la RTX 2060 de 6 GB conviene
    // 0.75 o 1.0; el denoiser temporal reconstruye el ruido de 1 spp.
    float renderScale = 1.0f;
    uint32_t framesInFlight = 2; // 2 = ping-pong de historial y menos latencia
    bool vsync = true;
    bool enableValidation = false; // capa de validación Vulkan (debug)
    bool enableDenoiser = true;
    std::string shaderDir; // carpeta con los .spv compilados por CMake
};

// Geometría indexada. arrays SoA en espacio de objeto; el backend copia los datos.
struct MeshDesc {
    std::span<const float> positions;    // 3 * vertexCount
    std::span<const float> normals;      // 3 * vertexCount (vacío => se calculan)
    std::span<const float> uvs;          // 2 * vertexCount (vacío => ceros)
    std::span<const uint32_t> indices;   // 3 * triangleCount (triángulos)
    // Si es true el BLAS se construye SIN el flag OPAQUE para que AnyHit pueda
    // descartar píxeles con alpha < alphaCutoff (hojas, rejas, etc.).
    bool alphaTested = false;
};

enum class PixelFormat : uint8_t { RGBA8_SRGB, RGBA8_UNORM };

struct TextureDesc {
    uint32_t width = 0;
    uint32_t height = 0;
    PixelFormat format = PixelFormat::RGBA8_SRGB;
    std::span<const uint8_t> pixels; // width * height * 4 bytes, sin mips
};

struct MaterialDesc {
    Vec4 baseColor{1.0f, 1.0f, 1.0f, 1.0f}; // rgb lineal + opacidad
    Vec3 emission{0.0f, 0.0f, 0.0f};
    float emissionStrength = 0.0f;
    float roughness = 0.7f; // 0..1
    float metallic = 0.0f;  // 0..1
    float alphaCutoff = 0.0f; // >0 activa alpha test (requiere MeshDesc::alphaTested)
    TextureHandle albedoTexture{};
};

struct InstanceDesc {
    MeshHandle mesh{};
    MaterialHandle material{}; // debe ser válido
    Mat4 transform{};          // objeto -> mundo (column-major)
    // "dynamic" es informativo: las instancias rígidas se mueven actualizando
    // sólo la TLAS; la malla (BLAS) no se reconstruye.
    bool dynamic = false;
    bool visible = true;
};

enum class LightType : uint8_t { Directional = 0, Point = 1, Spot = 2 };

struct LightDesc {
    LightType type = LightType::Point;
    Vec3 position{0.0f, 3.0f, 0.0f};
    Vec3 direction{-0.5f, -1.0f, -0.3f}; // dirección de emisión (dir/spot)
    Vec3 color{1.0f, 1.0f, 1.0f};
    float intensity = 1.0f;
    float range = 12.0f;        // point/spot: distancia de corte
    float innerConeDeg = 20.0f; // spot
    float outerConeDeg = 35.0f; // spot
};

struct EnvironmentDesc {
    Vec3 skyZenith{0.05f, 0.12f, 0.35f};
    Vec3 skyHorizon{0.55f, 0.68f, 0.90f};
    Vec3 groundColor{0.10f, 0.09f, 0.08f};
    Vec3 sunDirection{0.45f, 0.80f, 0.38f}; // dirección HACIA el sol (se normaliza)
    Vec3 sunColor{1.0f, 0.95f, 0.85f};
    float sunIntensity = 3.0f;
    float ambientIntensity = 0.35f;
    float fogDensity = 0.0f; // reservado
    float exposure = 1.0f;
};

struct CameraDesc {
    Mat4 view{};       // mundo -> vista (OpenGL, -Z delante)
    Mat4 proj{};       // vista -> clip (OpenGL, z en [-1,1])
    Vec3 position{};   // posición de cámara en mundo (= inverse(view) * origen)
};

struct FrameDesc {
    CameraDesc camera;
    std::span<const InstanceDesc> instances;
    std::span<const LightDesc> lights;
    EnvironmentDesc environment;
    bool denoise = true;       // usa el denoiser temporal si está habilitado
    bool resetHistory = false; // corte de cámara/teleport => descarta historial
    float deltaSeconds = 1.0f / 60.0f;
};

struct RendererStats {
    uint64_t frameIndex = 0;
    uint32_t renderWidth = 0, renderHeight = 0;
    uint32_t windowWidth = 0, windowHeight = 0;
    uint32_t instanceCount = 0;
    uint32_t triangleCount = 0;
    uint32_t materialCount = 0;
    uint32_t textureCount = 0;
    uint64_t vramAllocatedBytes = 0; // bloques comprometidos por el asignador
    uint64_t vramBudgetBytes = 0;    // presupuesto del heap device-local (si se conoce)
    double lastCpuFrameMs = 0.0;
    bool historyValid = false;
};

// Interfaz única del renderizador. No expone tipos de Vulkan/DX12.
class IRenderer {
public:
    virtual ~IRenderer() = default;

    virtual bool initialize(const RendererInitDesc& desc, std::string& error) = 0;
    virtual void shutdown() = 0;

    // Recursos residentes (llamar antes del bucle o entre frames; internamente
    // sincroniza la GPU cuando hace falta).
    virtual MeshHandle createMesh(const MeshDesc& desc) = 0;
    virtual void destroyMesh(MeshHandle mesh) = 0;
    virtual TextureHandle createTexture(const TextureDesc& desc) = 0;
    virtual void destroyTexture(TextureHandle tex) = 0;
    virtual MaterialHandle createMaterial(const MaterialDesc& desc) = 0;
    virtual void updateMaterial(MaterialHandle material, const MaterialDesc& desc) = 0;
    virtual void destroyMaterial(MaterialHandle material) = 0;
    virtual MaterialHandle defaultMaterial() const = 0;

    // Ventana (framebuffer) y escala de render.
    virtual void resize(uint32_t windowWidth, uint32_t windowHeight, float renderScale) = 0;

    // Construye TLAS + FrameUniforms, traza rayos, aplica denoiser temporal,
    // tonemap y presenta. Devuelve false sólo ante error irrecuperable.
    virtual bool renderFrame(const FrameDesc& frame, std::string* error = nullptr) = 0;

    virtual void waitIdle() = 0;
    virtual std::string backendName() const = 0;
    virtual RendererStats stats() const = 0;
};

// Fábrica del backend. Devuelve nullptr y rellena error si no está disponible.
std::unique_ptr<IRenderer> createRenderer(RendererBackend backend, std::string* error = nullptr);

} // namespace glados::render
