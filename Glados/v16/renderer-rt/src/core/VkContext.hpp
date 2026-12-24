// Contexto Vulkan: instancia, superficie nativa, selección de GPU con soporte
// de ray tracing por hardware (RTX 2060 / Turing), dispositivo lógico, cola
// gráfica+compute+present y propiedades de ray tracing.
#pragma once

#include "../include/glados/render/IRenderer.hpp"
#include "GpuAllocator.hpp"
#include "VkCommon.hpp"

#include <string>

namespace glados::render::vk {

class VkContext {
public:
    bool init(const NativeWindow& window, bool enableValidation, std::string& error);
    void shutdown();

    VkInstance instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT debugMessenger = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    bool surfaceEnabled = false;

    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    uint32_t queueFamily = 0;

    VkPhysicalDeviceProperties props{};
    VkPhysicalDeviceMemoryProperties memProps{};
    VkPhysicalDeviceRayTracingPipelinePropertiesKHR rtProps{
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_PROPERTIES_KHR};
    VkPhysicalDeviceAccelerationStructurePropertiesKHR asProps{
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR};

    GpuAllocator allocator;
    std::string deviceSummary;

private:
    WindowSystem m_surfaceSystem = WindowSystem::None;

    bool createInstance(bool enableValidation, std::string& error);
    bool createSurface(const NativeWindow& window, std::string& error);
    bool pickPhysicalDevice(std::string& error);
    bool createDevice(bool enableValidation, std::string& error);
    bool hasDeviceExtension(VkPhysicalDevice phys, const char* name) const;
    std::vector<std::string> queryDeviceExtensions(VkPhysicalDevice phys) const;
};

} // namespace glados::render::vk
