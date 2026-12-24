#include "VkSwapchain.hpp"

#include <algorithm>
#include <sstream>

namespace glados::render::vk {

void VkSwapchain::destroySemaphores() {
    for (VkSemaphore s : m_renderFinished) {
        if (s != VK_NULL_HANDLE) vkDestroySemaphore(m_info.device, s, nullptr);
    }
    m_renderFinished.clear();
}

void VkSwapchain::destroy() {
    if (m_info.device == VK_NULL_HANDLE) return;
    destroySemaphores();
    if (m_swapchain != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(m_info.device, m_swapchain, nullptr);
        m_swapchain = VK_NULL_HANDLE;
    }
    m_images.clear();
    m_extent = {0, 0};
}

bool VkSwapchain::create(const CreateInfo& info, uint32_t width, uint32_t height, std::string& error) {
    if (info.surface == VK_NULL_HANDLE) { error = "Swapchain: surface nula"; return false; }
    m_info = info;
    m_requestedWidth = width;
    m_requestedHeight = height;

    VkSurfaceCapabilitiesKHR caps{};
    VkResult r = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(info.physicalDevice, info.surface, &caps);
    if (r != VK_SUCCESS) { error = std::string("vkGetPhysicalDeviceSurfaceCapabilitiesKHR: ") + resultName(r); return false; }

    // Formato: preferimos UNORM para tonemapear/codificar sRGB en el compute
    // (evita dobles codificaciones). Si sólo hay _SRGB, el composite escribe
    // lineal y el blit hace la conversión.
    uint32_t fmtCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(info.physicalDevice, info.surface, &fmtCount, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(fmtCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(info.physicalDevice, info.surface, &fmtCount, formats.data());
    if (formats.empty()) { error = "La superficie no expone formatos"; return false; }

    int bestScore = -1;
    for (const auto& f : formats) {
        if (f.colorSpace != VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) continue;
        int score = -1;
        bool srgb = false;
        switch (f.format) {
            case VK_FORMAT_B8G8R8A8_UNORM: score = 100; break;
            case VK_FORMAT_R8G8B8A8_UNORM: score = 90; break;
            case VK_FORMAT_B8G8R8A8_SRGB: score = 80; srgb = true; break;
            case VK_FORMAT_R8G8B8A8_SRGB: score = 70; srgb = true; break;
            default: break;
        }
        if (score > bestScore) { bestScore = score; m_format = f.format; m_colorSpace = f.colorSpace; m_isSrgb = srgb; }
    }
    if (bestScore < 0) {
        // Último recurso: el primer formato disponible.
        m_format = formats[0].format;
        m_colorSpace = formats[0].colorSpace;
        m_isSrgb = (m_format == VK_FORMAT_B8G8R8A8_SRGB || m_format == VK_FORMAT_R8G8B8A8_SRGB);
    }

    // Extensión: si la superficie manda (currentExtent != 0xFFFFFFFF) se usa esa.
    if (caps.currentExtent.width != 0xFFFFFFFFu && caps.currentExtent.height != 0xFFFFFFFFu) {
        m_extent = caps.currentExtent;
    } else {
        m_extent.width = std::clamp(width, caps.minImageExtent.width, caps.maxImageExtent.width);
        m_extent.height = std::clamp(height, caps.minImageExtent.height, caps.maxImageExtent.height);
    }
    if (m_extent.width == 0 || m_extent.height == 0) {
        error = "Swapchain: extensión 0x0 (ventana minimizada)";
        return false;
    }

    // Modo de presentación.
    uint32_t pmCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(info.physicalDevice, info.surface, &pmCount, nullptr);
    std::vector<VkPresentModeKHR> modes(pmCount);
    vkGetPhysicalDeviceSurfacePresentModesKHR(info.physicalDevice, info.surface, &pmCount, modes.data());
    VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
    auto hasMode = [&](VkPresentModeKHR m) { return std::find(modes.begin(), modes.end(), m) != modes.end(); };
    if (info.vsync) {
        if (hasMode(VK_PRESENT_MODE_MAILBOX_KHR)) mode = VK_PRESENT_MODE_MAILBOX_KHR;
    } else {
        if (hasMode(VK_PRESENT_MODE_IMMEDIATE_KHR)) mode = VK_PRESENT_MODE_IMMEDIATE_KHR;
        else if (hasMode(VK_PRESENT_MODE_MAILBOX_KHR)) mode = VK_PRESENT_MODE_MAILBOX_KHR;
    }

    uint32_t imageCount = std::max(3u, caps.minImageCount);
    if (caps.maxImageCount > 0 && imageCount > caps.maxImageCount) imageCount = caps.maxImageCount;

    VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    ci.surface = info.surface;
    ci.minImageCount = imageCount;
    ci.imageFormat = m_format;
    ci.imageColorSpace = m_colorSpace;
    ci.imageExtent = m_extent;
    ci.imageArrayLayers = 1;
    ci.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ci.preTransform = (caps.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR)
                          ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR : caps.currentTransform;
    ci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    // Si el compositor no soporta OPAQUE, elegir el primer alpha soportado.
    if (!(caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)) {
        const VkCompositeAlphaFlagBitsKHR alphas[] = {
            VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR};
        for (auto a : alphas) if (caps.supportedCompositeAlpha & a) { ci.compositeAlpha = a; break; }
    }
    ci.presentMode = mode;
    ci.clipped = VK_TRUE;
    ci.oldSwapchain = VK_NULL_HANDLE;

    r = vkCreateSwapchainKHR(info.device, &ci, nullptr, &m_swapchain);
    if (r != VK_SUCCESS) { error = std::string("vkCreateSwapchainKHR: ") + resultName(r); return false; }

    uint32_t count = 0;
    vkGetSwapchainImagesKHR(info.device, m_swapchain, &count, nullptr);
    m_images.resize(count);
    vkGetSwapchainImagesKHR(info.device, m_swapchain, &count, m_images.data());

    // Un semáforo "render finished" por imagen del swapchain: el present puede
    // seguir esperando mientras el frame siguiente usa otro semáforo.
    m_renderFinished.resize(count, VK_NULL_HANDLE);
    VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    for (uint32_t i = 0; i < count; ++i) {
        r = vkCreateSemaphore(info.device, &si, nullptr, &m_renderFinished[i]);
        if (r != VK_SUCCESS) { error = std::string("vkCreateSemaphore(renderFinished): ") + resultName(r); return false; }
    }
    return true;
}

bool VkSwapchain::recreate(uint32_t width, uint32_t height, std::string& error) {
    if (m_info.surface == VK_NULL_HANDLE) { error = "recreate sin surface"; return false; }
    VkSwapchain old = m_swapchain;
    // Se destruye antes de recrear para no depender de oldSwapchain en drivers
    // viejos; el renderizador ya habrá hecho vkDeviceWaitIdle.
    m_swapchain = VK_NULL_HANDLE;
    destroySemaphores();
    if (old != VK_NULL_HANDLE) vkDestroySwapchainKHR(m_info.device, old, nullptr);
    m_images.clear();
    return create(m_info, width, height, error);
}

VkResult VkSwapchain::acquire(VkSemaphore imageAvailable, uint32_t* imageIndex) {
    return vkAcquireNextImageKHR(m_info.device, m_swapchain, UINT64_MAX, imageAvailable,
                                 VK_NULL_HANDLE, imageIndex);
}

VkResult VkSwapchain::present(VkQueue queue, uint32_t imageIndex) {
    VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    pi.waitSemaphoreCount = 1;
    pi.pWaitSemaphores = &m_renderFinished[imageIndex];
    pi.swapchainCount = 1;
    pi.pSwapchains = &m_swapchain;
    pi.pImageIndices = &imageIndex;
    return vkQueuePresentKHR(queue, &pi);
}

} // namespace glados::render::vk
