// Swapchain Vulkan: imágenes de presentación + semáforos por imagen.
// El renderizado interno ocurre en imágenes offscreen; aquí sólo se hace blit
// de la imagen LDR final (con escalado si renderScale < 1) y se presenta.
#pragma once

#include "VkCommon.hpp"

#include <string>
#include <vector>

namespace glados::render::vk {

class VkSwapchain {
public:
    struct CreateInfo {
        VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
        VkDevice device = VK_NULL_HANDLE;
        VkSurfaceKHR surface = VK_NULL_HANDLE;
        uint32_t queueFamily = 0;
        bool vsync = true;
    };

    bool create(const CreateInfo& info, uint32_t width, uint32_t height, std::string& error);
    bool recreate(uint32_t width, uint32_t height, std::string& error);
    void destroy();

    bool valid() const { return m_swapchain != VK_NULL_HANDLE; }
    VkResult acquire(VkSemaphore imageAvailable, uint32_t* imageIndex);
    VkResult present(VkQueue queue, uint32_t imageIndex);
    VkSemaphore renderFinishedSemaphore(uint32_t imageIndex) const { return m_renderFinished[imageIndex]; }

    VkSwapchainKHR handle() const { return m_swapchain; }
    VkFormat format() const { return m_format; }
    // true si el formato del swapchain ya codifica sRGB (el composite no debe
    // codificar a mano); false => UNORM y el composite aplica sRGB.
    bool isSrgb() const { return m_isSrgb; }
    VkExtent2D extent() const { return m_extent; }
    uint32_t width() const { return m_extent.width; }
    uint32_t height() const { return m_extent.height; }
    const std::vector<VkImage>& images() const { return m_images; }

private:
    void destroySemaphores();

    CreateInfo m_info{};
    VkSwapchainKHR m_swapchain = VK_NULL_HANDLE;
    VkFormat m_format = VK_FORMAT_UNDEFINED;
    VkColorSpaceKHR m_colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    VkExtent2D m_extent{0, 0};
    bool m_isSrgb = false;
    std::vector<VkImage> m_images;
    std::vector<VkSemaphore> m_renderFinished;
    uint32_t m_requestedWidth = 0;
    uint32_t m_requestedHeight = 0;
};

} // namespace glados::render::vk
