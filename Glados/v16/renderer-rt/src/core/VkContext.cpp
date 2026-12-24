#include "VkContext.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace glados::render::vk {

namespace {

const char* kValidationLayer = "VK_LAYER_KHRONOS_validation";

VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT /*type*/,
    const VkDebugUtilsMessengerCallbackDataEXT* data,
    void* /*userData*/) {
    const char* level = (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) ? "ERROR"
                      : (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) ? "WARN" : "INFO";
    std::fprintf(stderr, "[Vulkan %s] %s\n", level, data->pMessage);
    return VK_FALSE;
}

std::vector<VkExtensionProperties> enumerateInstanceExtensions() {
    uint32_t n = 0;
    vkEnumerateInstanceExtensionProperties(nullptr, &n, nullptr);
    std::vector<VkExtensionProperties> out(n);
    vkEnumerateInstanceExtensionProperties(nullptr, &n, out.data());
    return out;
}

bool hasName(const std::vector<VkExtensionProperties>& exts, const char* name) {
    for (const auto& e : exts) if (std::strcmp(e.extensionName, name) == 0) return true;
    return false;
}

bool layerAvailable(const char* name) {
    uint32_t n = 0;
    vkEnumerateInstanceLayerProperties(&n, nullptr);
    std::vector<VkLayerProperties> layers(n);
    vkEnumerateInstanceLayerProperties(&n, layers.data());
    for (const auto& l : layers) if (std::strcmp(l.layerName, name) == 0) return true;
    return false;
}

// Extensiones de instancia necesarias para crear la superficie nativa.
const char* platformSurfaceExtension(WindowSystem system) {
    switch (system) {
        case WindowSystem::Win32: return "VK_KHR_win32_surface";
        case WindowSystem::Xlib: return "VK_KHR_xlib_surface";
        case WindowSystem::Xcb: return "VK_KHR_xcb_surface";
        case WindowSystem::Wayland: return "VK_KHR_wayland_surface";
        default: return nullptr;
    }
}

} // namespace

bool VkContext::createInstance(bool enableValidation, std::string& error) {
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "GladosRT";
    app.applicationVersion = VK_MAKE_VERSION(0, 16, 0);
    app.pEngineName = "Glados";
    app.engineVersion = VK_MAKE_VERSION(0, 16, 0);
    // Vulkan 1.2 es el mínimo para SPIR-V 1.4 y KHR ray tracing en Turing.
    app.apiVersion = VK_API_VERSION_1_2;

    std::vector<const char*> layers;
    std::vector<const char*> exts;
    if (enableValidation) {
        if (layerAvailable(kValidationLayer)) layers.push_back(kValidationLayer);
        else std::fprintf(stderr, "[GladosRT] Aviso: capa de validación no disponible; se continúa sin ella.\n");
        if (hasName(enumerateInstanceExtensions(), VK_EXT_DEBUG_UTILS_EXTENSION_NAME))
            exts.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    }

    std::vector<VkExtensionProperties> available = enumerateInstanceExtensions();
    auto addExt = [&](const char* name) {
        if (hasName(available, name)) exts.push_back(name);
    };
    addExt(VK_KHR_SURFACE_EXTENSION_NAME);
    if (const char* plat = platformSurfaceExtension(m_surfaceSystem)) addExt(plat);

    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ci.pApplicationInfo = &app;
    ci.enabledLayerCount = static_cast<uint32_t>(layers.size());
    ci.ppEnabledLayerNames = layers.data();
    ci.enabledExtensionCount = static_cast<uint32_t>(exts.size());
    ci.ppEnabledExtensionNames = exts.data();

    VkResult r = vkCreateInstance(&ci, nullptr, &instance);
    if (r != VK_SUCCESS) { error = std::string("vkCreateInstance: ") + resultName(r); return false; }

    if (enableValidation && !exts.empty() &&
        std::strcmp(exts.back(), VK_EXT_DEBUG_UTILS_EXTENSION_NAME) == 0) {
        VkDebugUtilsMessengerCreateInfoEXT dci{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
        dci.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                              VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
        dci.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                          VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                          VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        dci.pfnUserCallback = debugCallback;
        auto fn = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
        if (fn) fn(instance, &dci, nullptr, &debugMessenger);
    }
    return true;
}

bool VkContext::createSurface(const NativeWindow& window, std::string& error) {
    VkResult r = VK_ERROR_INITIALIZATION_FAILED;
    if (window.system == WindowSystem::None) {
        surfaceEnabled = false;
        return true;
    }
    surfaceEnabled = true;
    switch (window.system) {
#if defined(VK_USE_PLATFORM_WIN32_KHR)
        case WindowSystem::Win32: {
            VkWin32SurfaceCreateInfoKHR ci{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};
            ci.hinstance = GetModuleHandleA(nullptr);
            ci.hwnd = static_cast<HWND>(window.handle);
            r = vkCreateWin32SurfaceKHR(instance, &ci, nullptr, &surface);
            break;
        }
#endif
#if defined(VK_USE_PLATFORM_XLIB_KHR)
        case WindowSystem::Xlib: {
            VkXlibSurfaceCreateInfoKHR ci{VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR};
            ci.dpy = static_cast<Display*>(window.display);
            ci.window = static_cast<Window>(reinterpret_cast<uintptr_t>(window.handle));
            r = vkCreateXlibSurfaceKHR(instance, &ci, nullptr, &surface);
            break;
        }
#endif
#if defined(VK_USE_PLATFORM_XCB_KHR)
        case WindowSystem::Xcb: {
            VkXcbSurfaceCreateInfoKHR ci{VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR};
            ci.connection = static_cast<xcb_connection_t*>(window.display);
            ci.window = static_cast<xcb_window_t>(reinterpret_cast<uintptr_t>(window.handle));
            r = vkCreateXcbSurfaceKHR(instance, &ci, nullptr, &surface);
            break;
        }
#endif
#if defined(VK_USE_PLATFORM_WAYLAND_KHR)
        case WindowSystem::Wayland: {
            VkWaylandSurfaceCreateInfoKHR ci{VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR};
            ci.display = static_cast<struct wl_display*>(window.display);
            ci.surface = static_cast<struct wl_surface*>(window.handle);
            r = vkCreateWaylandSurfaceKHR(instance, &ci, nullptr, &surface);
            break;
        }
#endif
        default:
            error = "Sistema de ventanas no soportado por este build (¿falta VK_USE_PLATFORM_*?)";
            return false;
    }
    if (r != VK_SUCCESS) {
        error = std::string("No se pudo crear la superficie Vulkan: ") + resultName(r);
        return false;
    }
    return true;
}

std::vector<std::string> VkContext::queryDeviceExtensions(VkPhysicalDevice phys) const {
    uint32_t n = 0;
    vkEnumerateDeviceExtensionProperties(phys, nullptr, &n, nullptr);
    std::vector<VkExtensionProperties> exts(n);
    vkEnumerateDeviceExtensionProperties(phys, nullptr, &n, exts.data());
    std::vector<std::string> out;
    out.reserve(n);
    for (const auto& e : exts) out.emplace_back(e.extensionName);
    return out;
}

bool VkContext::hasDeviceExtension(VkPhysicalDevice phys, const char* name) const {
    return std::find(queryDeviceExtensions(phys).begin(), queryDeviceExtensions(phys).end(), name) !=
           queryDeviceExtensions(phys).end();
}

bool VkContext::pickPhysicalDevice(std::string& error) {
    uint32_t count = 0;
    VkResult r = vkEnumeratePhysicalDevices(instance, &count, nullptr);
    if (r != VK_SUCCESS || count == 0) {
        error = "No hay GPUs Vulkan disponibles";
        return false;
    }
    std::vector<VkPhysicalDevice> devices(count);
    vkEnumeratePhysicalDevices(instance, &count, devices.data());

    VkPhysicalDevice best = VK_NULL_HANDLE;
    int bestScore = -1;
    std::string lastReason;

    for (VkPhysicalDevice phys : devices) {
        VkPhysicalDeviceProperties p{};
        vkGetPhysicalDeviceProperties(phys, &p);
        if (p.apiVersion < VK_API_VERSION_1_2) { lastReason = "API < 1.2"; continue; }

        const auto exts = queryDeviceExtensions(phys);
        auto hasExt = [&](const char* name) {
            return std::find(exts.begin(), exts.end(), std::string(name)) != exts.end();
        };
        if (!hasExt(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME)) { lastReason = "sin VK_KHR_acceleration_structure"; continue; }
        if (!hasExt(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME)) { lastReason = "sin VK_KHR_ray_tracing_pipeline"; continue; }
        if (surfaceEnabled && !hasExt(VK_KHR_SWAPCHAIN_EXTENSION_NAME)) { lastReason = "sin VK_KHR_swapchain"; continue; }

        // Comprobar queue family que sirva para graphics+compute+present.
        uint32_t qfCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(phys, &qfCount, nullptr);
        std::vector<VkQueueFamilyProperties> qfs(qfCount);
        vkGetPhysicalDeviceQueueFamilyProperties(phys, &qfCount, qfs.data());
        int chosenFamily = -1;
        for (uint32_t i = 0; i < qfCount; ++i) {
            if (!(qfs[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) continue;
            if (!(qfs[i].queueFlags & VK_QUEUE_COMPUTE_BIT)) continue;
            if (surfaceEnabled) {
                VkBool32 present = VK_FALSE;
                vkGetPhysicalDeviceSurfaceSupportKHR(phys, i, surface, &present);
                if (!present) continue;
            }
            chosenFamily = static_cast<int>(i);
            break;
        }
        if (chosenFamily < 0) { lastReason = "sin cola gráfica+compute+present"; continue; }

        // Comprobar features de ray tracing por hardware.
        VkPhysicalDeviceRayTracingPipelineFeaturesKHR rtFeat{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR};
        VkPhysicalDeviceAccelerationStructureFeaturesKHR asFeat{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR};
        VkPhysicalDeviceVulkan12Features v12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
        VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
        f2.pNext = &v12;
        v12.pNext = &asFeat;
        asFeat.pNext = &rtFeat;
        vkGetPhysicalDeviceFeatures2(phys, &f2);
        if (!rtFeat.rayTracingPipeline) { lastReason = "rayTracingPipeline no soportado"; continue; }
        if (!asFeat.accelerationStructure) { lastReason = "accelerationStructure no soportada"; continue; }
        if (!v12.bufferDeviceAddress) { lastReason = "bufferDeviceAddress no soportado"; continue; }
        if (!v12.shaderSampledImageArrayNonUniformIndexing) { lastReason = "sampler array nonuniform indexing no soportado"; continue; }

        int score = 0;
        if (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) score += 1000;
        if (p.vendorID == 0x10DE) score += 300; // NVIDIA (RTX 2060 = TU106)
        // Preferir GPUs con heap device-local grande (6 GB en la 2060).
        VkPhysicalDeviceMemoryProperties mp{};
        vkGetPhysicalDeviceMemoryProperties(phys, &mp);
        VkDeviceSize devLocal = 0;
        for (uint32_t i = 0; i < mp.memoryTypeCount; ++i) {
            if (mp.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) {
                devLocal = std::max(devLocal, mp.memoryHeaps[mp.memoryTypes[i].heapIndex].size);
            }
        }
        if (devLocal >= (4ull << 30)) score += 100;
        if (hasExt(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME)) score += 10;

        if (score > bestScore) { best = phys; bestScore = score; }
    }

    if (best == VK_NULL_HANDLE) {
        error = "No se encontró una GPU con ray tracing por hardware (VK_KHR_ray_tracing_pipeline). "
                "Se requiere NVIDIA RTX (Turing o superior) con drivers recientes. Último motivo: " + lastReason;
        return false;
    }
    physicalDevice = best;
    return true;
}

bool VkContext::createDevice(bool enableValidation, std::string& error) {
    const auto available = queryDeviceExtensions(physicalDevice);
    auto hasExt = [&](const char* name) {
        return std::find(available.begin(), available.end(), std::string(name)) != available.end();
    };

    // Extensiones de dispositivo: RT + dependencias + swapchain + presupuesto.
    std::vector<const char*> exts;
    exts.push_back(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
    exts.push_back(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);
    // Dependencias: se habilitan si el driver las expone como extensión (en
    // Vulkan 1.2 algunas pueden estar ya promocionadas al core).
    const char* deps[] = {
        VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME,
        VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME,
        VK_KHR_SPIRV_1_4_EXTENSION_NAME,
        VK_KHR_SHADER_FLOAT_CONTROLS_EXTENSION_NAME,
        VK_EXT_DESCRIPTOR_INDEXING_EXTENSION_NAME,
    };
    for (const char* d : deps) if (hasExt(d)) exts.push_back(d);
    if (surfaceEnabled && hasExt(VK_KHR_SWAPCHAIN_EXTENSION_NAME))
        exts.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    if (hasExt(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME)) exts.push_back(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);

    // Familias de cola: una sola cola graphics+compute+present.
    uint32_t qfCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &qfCount, nullptr);
    std::vector<VkQueueFamilyProperties> qfs(qfCount);
    vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &qfCount, qfs.data());
    queueFamily = UINT32_MAX;
    for (uint32_t i = 0; i < qfCount; ++i) {
        if (!(qfs[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) continue;
        if (!(qfs[i].queueFlags & VK_QUEUE_COMPUTE_BIT)) continue;
        if (surfaceEnabled) {
            VkBool32 present = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(physicalDevice, i, surface, &present);
            if (!present) continue;
        }
        queueFamily = i;
        break;
    }
    if (queueFamily == UINT32_MAX) { error = "No hay queue family válida"; return false; }

    // Cadena de features.
    VkPhysicalDeviceRayTracingPipelineFeaturesKHR rtFeat{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR};
    rtFeat.rayTracingPipeline = VK_TRUE;

    VkPhysicalDeviceAccelerationStructureFeaturesKHR asFeat{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR};
    asFeat.accelerationStructure = VK_TRUE;
    asFeat.pNext = &rtFeat;

    VkPhysicalDeviceVulkan12Features v12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    v12.bufferDeviceAddress = VK_TRUE;
    v12.descriptorIndexing = VK_TRUE;
    v12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
    v12.pNext = &asFeat;

    VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    f2.features.shaderSampledImageArrayDynamicIndexing = VK_TRUE;
    f2.features.shaderInt64 = VK_FALSE;
    f2.pNext = &v12;

    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qci.queueFamilyIndex = queueFamily;
    qci.queueCount = 1;
    float priority = 1.0f;
    qci.pQueuePriorities = &priority;

    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.pNext = &f2;
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    dci.enabledExtensionCount = static_cast<uint32_t>(exts.size());
    dci.ppEnabledExtensionNames = exts.data();

    VkResult r = vkCreateDevice(physicalDevice, &dci, nullptr, &device);
    if (r != VK_SUCCESS) { error = std::string("vkCreateDevice: ") + resultName(r); return false; }
    vkGetDeviceQueue(device, queueFamily, 0, &queue);
    (void)enableValidation;

    // Propiedades de ray tracing (alineaciones del SBT, scratch, etc.).
    VkPhysicalDeviceProperties2 p2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
    VkPhysicalDeviceRayTracingPipelinePropertiesKHR rtProps2{
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_PROPERTIES_KHR};
    VkPhysicalDeviceAccelerationStructurePropertiesKHR asProps2{
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR};
    p2.pNext = &rtProps2;
    rtProps2.pNext = &asProps2;
    vkGetPhysicalDeviceProperties2(physicalDevice, &p2);
    rtProps = rtProps2;
    asProps = asProps2;
    props = p2.properties;
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProps);

    allocator.init(device, physicalDevice, instance);

    char buf[512];
    std::snprintf(buf, sizeof(buf), "%s (vendor 0x%04x, device 0x%04x, Vulkan %u.%u.%u, RT hw)",
                  props.deviceName, props.vendorID, props.deviceID,
                  VK_VERSION_MAJOR(props.apiVersion), VK_VERSION_MINOR(props.apiVersion),
                  VK_VERSION_PATCH(props.apiVersion));
    deviceSummary = buf;
    return true;
}

bool VkContext::init(const NativeWindow& window, bool enableValidation, std::string& error) {
    m_surfaceSystem = window.system;
    if (!createInstance(enableValidation, error)) return false;
    if (!createSurface(window, error)) return false;
    if (!pickPhysicalDevice(error)) return false;
    if (!createDevice(enableValidation, error)) return false;
    return true;
}

void VkContext::shutdown() {
    if (device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(device);
        allocator.shutdown(); // libera cualquier bloque restante
        vkDestroyDevice(device, nullptr);
        device = VK_NULL_HANDLE;
    }
    if (surface != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(instance, surface, nullptr);
        surface = VK_NULL_HANDLE;
    }
    if (debugMessenger != VK_NULL_HANDLE && instance != VK_NULL_HANDLE) {
        auto fn = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"));
        if (fn) fn(instance, debugMessenger, nullptr);
        debugMessenger = VK_NULL_HANDLE;
    }
    if (instance != VK_NULL_HANDLE) {
        vkDestroyInstance(instance, nullptr);
        instance = VK_NULL_HANDLE;
    }
}

} // namespace glados::render::vk
