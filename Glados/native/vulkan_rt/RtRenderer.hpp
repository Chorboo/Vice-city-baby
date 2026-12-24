#pragma once

#include <vulkan/vulkan.h>
#include <cstdint>
#include <vector>

struct GLFWwindow;

namespace glados::vkrt {

// CPU-side scene contract. The editor can fill this from its existing object model.
struct Vertex {
  float position[3];
  float normal[3];
  float uv[2];
};

struct Mesh {
  std::vector<std::uint32_t> colors;
  std::vector<Vertex> vertices;
  std::vector<std::uint32_t> indices;
  bool dynamic = false;
};

struct Instance {
  std::uint32_t mesh = 0;
  float transform[12] = {
    1, 0, 0, 0,
    0, 1, 0, 0,
    0, 0, 1, 0
  };
  std::uint32_t customIndex = 0;
  std::uint8_t mask = 0xff;
};

struct Scene {
  std::vector<Mesh> meshes;
  std::vector<Instance> instances;
};

struct RendererConfig {
  std::uint32_t width = 1280;
  std::uint32_t height = 720;
  std::uint32_t maxFramesInFlight = 2;
  std::uint32_t raysPerPixel = 1;
  bool enableValidation = true;
  bool enableTemporalDenoiser = true;
  float focal = 1.7f;
  bool shadows = true;
  float bounces = 0, distance = 80;
  int dlss = 0;
  int fsr = 0;
  float renderScale = 1;
};

class RtRenderer {
public:
  RtRenderer(GLFWwindow* window, const RendererConfig& config);
  ~RtRenderer();

  RtRenderer(const RtRenderer&) = delete;
  RtRenderer& operator=(const RtRenderer&) = delete;

  // Builds BLASes and the TLAS. Re-upload only when topology/transforms changed.
  void uploadScene(const Scene& scene);
  // Rebuilds the TLAS with VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR
  // when only instance transforms changed.
  void updateInstanceTransforms(const std::vector<Instance>& instances);
  void drawFrame(float timeSeconds);
  void resize(std::uint32_t width, std::uint32_t height);
  void configureQuality(std::uint32_t raysPerPixel, bool temporalDenoiser);
  bool supportsHardwareRayTracing() const { return rayTracingSupported_; }
  void uploadEditorPreview(const Scene& scene) { uploadScene(scene); }

private:
  struct Buffer {
    VkBuffer handle = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkDeviceSize size = 0;
    VkDeviceAddress address = 0;
  };
  struct AccelerationStructure {
    VkAccelerationStructureKHR handle = VK_NULL_HANDLE;
    Buffer storage;
    VkDeviceAddress address = 0;
  };
  struct Frame {
    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    VkSemaphore imageAvailable = VK_NULL_HANDLE;
    VkSemaphore renderFinished = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
  };

  void createInstance();
  void createSurface();
  void selectPhysicalDevice();
  void createDevice();
  void createAllocatorState();
  void createSwapchain();
  void createCommandResources();
  void createOutputImages();
  void createDescriptors();
  void createRayTracingPipeline();
  void createTemporalDenoiser();
  void createTriangleFallbackScene();
  void destroySwapchainResources();
  void destroySceneResources();

  Buffer createBuffer(VkDeviceSize size, VkBufferUsageFlags usage,
                      VkMemoryPropertyFlags properties,
                      VkMemoryAllocateFlags flags = 0);
  void destroyBuffer(Buffer& buffer);
  void uploadBuffer(const void* data, VkDeviceSize size, Buffer& dst);
  VkCommandBuffer beginOneShot();
  void endOneShot(VkCommandBuffer commandBuffer);
  std::uint32_t findMemoryType(std::uint32_t bits,
                               VkMemoryPropertyFlags properties) const;
  VkDeviceAddress addressOf(VkBuffer buffer) const;
  VkShaderModule loadShader(const char* file) const;
  void submitTrace(VkCommandBuffer commandBuffer, std::uint32_t imageIndex,
                   float timeSeconds);
  void barrierImage(VkCommandBuffer commandBuffer, VkImage image,
                    VkImageLayout oldLayout, VkImageLayout newLayout,
                    VkPipelineStageFlags2 srcStage, VkPipelineStageFlags2 dstStage,
                    VkAccessFlags2 srcAccess, VkAccessFlags2 dstAccess);
  void check(VkResult result, const char* operation) const;

  GLFWwindow* window_ = nullptr;
  RendererConfig config_{};
  VkInstance instance_ = VK_NULL_HANDLE;
  VkDebugUtilsMessengerEXT debugMessenger_ = VK_NULL_HANDLE;
  VkSurfaceKHR surface_ = VK_NULL_HANDLE;
  VkPhysicalDevice physicalDevice_ = VK_NULL_HANDLE;
  VkDevice device_ = VK_NULL_HANDLE;
  VkQueue graphicsQueue_ = VK_NULL_HANDLE;
  VkQueue presentQueue_ = VK_NULL_HANDLE;
  std::uint32_t graphicsFamily_ = 0;
  std::uint32_t presentFamily_ = 0;
  VkPhysicalDeviceMemoryProperties memoryProperties_{};
  VkPhysicalDeviceRayTracingPipelinePropertiesKHR rtProperties_{
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_PROPERTIES_KHR
  };
  bool rayTracingSupported_ = false;

  VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
  VkFormat swapchainFormat_ = VK_FORMAT_B8G8R8A8_UNORM;
  VkExtent2D extent_{};
  VkExtent2D internal_{};
  struct Target {
    VkImage image{};
    VkDeviceMemory memory{};
    VkImageView view{};
  };
  Target depth_, motion_, resolved_;
  Target dilatedDepth_, dilatedMotion_, previousDepth_;
  struct Upscaler;
  Upscaler* upscaler_ = nullptr;
  unsigned sampleIndex_ = 0;
  void updateImages();
  void initUpscaler();
  void evaluateUpscaler(VkCommandBuffer command, float x, float y);
  std::vector<VkImage> swapchainImages_;
  std::vector<VkImageView> swapchainViews_;
  std::vector<bool> swapchainInitialized_;

  VkImage outputImage_ = VK_NULL_HANDLE;
  VkDeviceMemory outputMemory_ = VK_NULL_HANDLE;
  VkImageView outputView_ = VK_NULL_HANDLE;
  VkImage historyImage_ = VK_NULL_HANDLE;
  VkDeviceMemory historyMemory_ = VK_NULL_HANDLE;
  VkImageView historyView_ = VK_NULL_HANDLE;
  VkSampler linearSampler_ = VK_NULL_HANDLE;

  VkDescriptorSetLayout rtSetLayout_ = VK_NULL_HANDLE;
  VkDescriptorPool descriptorPool_ = VK_NULL_HANDLE;
  VkDescriptorSet rtSet_ = VK_NULL_HANDLE;
  VkPipelineLayout rtPipelineLayout_ = VK_NULL_HANDLE;
  VkPipeline rtPipeline_ = VK_NULL_HANDLE;
  VkPipelineLayout denoisePipelineLayout_ = VK_NULL_HANDLE;
  VkPipeline denoisePipeline_ = VK_NULL_HANDLE;

  VkCommandPool uploadPool_ = VK_NULL_HANDLE;
  std::vector<Frame> frames_;
  std::uint32_t frameIndex_ = 0;

  std::vector<Buffer> meshBuffers_;
  std::vector<std::uint32_t> faceOffsets_;
  std::vector<AccelerationStructure> blas_;
  AccelerationStructure tlas_{};
  Buffer instanceBuffer_{};
  Buffer sbtBuffer_{};
  VkStridedDeviceAddressRegionKHR raygenRegion_{};
  VkStridedDeviceAddressRegionKHR missRegion_{};
  VkStridedDeviceAddressRegionKHR hitRegion_{};
  VkStridedDeviceAddressRegionKHR callableRegion_{};
  VkQueryPool timestampQueryPool_ = VK_NULL_HANDLE;
  VkDeviceSize tlasUpdateScratchSize_ = 0;
  std::uint32_t tlasInstanceCount_ = 0;
  bool hasScene_ = false;
  bool outputInitialized_ = false;
  bool historyInitialized_ = false;
};

} // namespace glados::vkrt
