#include "RtRenderer.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <optional>
#include <set>
#include <stdexcept>
#ifdef GLADOS_FSR3
#include <FidelityFX/host/ffx_fsr3upscaler.h>
#include <FidelityFX/host/backends/vk/ffx_vk.h>
// The Linux backend omits the interpolation swapchain. Reject requests for it.
FfxErrorCode ffxSetFrameGenerationConfigToSwapchainVK(const FfxFrameGenerationConfig*) {
  return FFX_ERROR_INVALID_ARGUMENT;
}
#endif
#ifdef GLADOS_DLSS
#include <nvsdk_ngx_vk.h>
#include <nvsdk_ngx_helpers.h>
#include <nvsdk_ngx_helpers_vk.h>
#include <filesystem>
#endif

namespace glados::vkrt {
struct RtRenderer::Upscaler {
#ifdef GLADOS_FSR3
  FfxFsr3UpscalerContext context{};
  VkDeviceContext vk{};
  std::vector<unsigned char> scratch;
  static void verify(FfxErrorCode r) {
    if(r!=FFX_OK) throw std::runtime_error("FSR 3: "+std::to_string(r));
  }
#endif
#ifdef GLADOS_DLSS
  NVSDK_NGX_Parameter* params{};
  NVSDK_NGX_Handle* feature{};
  NVSDK_NGX_PerfQuality_Value quality{};
  static void check(NVSDK_NGX_Result r,const char* stage) {
    if (NVSDK_NGX_FAILED(r)) throw std::runtime_error(std::string("DLSS ")+stage+": "+std::to_string(unsigned(r)));
  }
#endif
};

void RtRenderer::initUpscaler() {
  internal_={std::max(1u,unsigned(extent_.width*config_.renderScale)),std::max(1u,unsigned(extent_.height*config_.renderScale))};
  if(config_.fsr) {
#ifdef GLADOS_FSR3
    upscaler_=new Upscaler{};
    auto& u=*upscaler_;
    u.vk={device_,physicalDevice_,vkGetDeviceProcAddr,vkGetInstanceProcAddr,instance_};
    u.scratch.resize(ffxGetScratchMemorySizeVK(physicalDevice_,1));
    FfxFsr3UpscalerContextDescription desc{};
    Upscaler::verify(ffxGetInterfaceVK(&desc.backendInterface,ffxGetDeviceVK(&u.vk),u.scratch.data(),u.scratch.size(),1));
    Upscaler::verify(ffxFsr3UpscalerGetRenderResolutionFromQualityMode(&internal_.width,&internal_.height,
      extent_.width,extent_.height,static_cast<FfxFsr3UpscalerQualityMode>(config_.fsr)));
    desc.maxRenderSize={internal_.width,internal_.height};
    desc.maxUpscaleSize={extent_.width,extent_.height};
    desc.flags=FFX_FSR3UPSCALER_ENABLE_HIGH_DYNAMIC_RANGE|FFX_FSR3UPSCALER_ENABLE_AUTO_EXPOSURE;
    Upscaler::verify(ffxFsr3UpscalerContextCreate(&u.context,&desc));
    return;
#else
    throw std::runtime_error("FSR 3 requiere el módulo FidelityFX");
#endif
  }
  if (!config_.dlss) return;
#ifdef GLADOS_DLSS
  if (!upscaler_) {
    upscaler_=new Upscaler{};
    const auto root=std::filesystem::path(GLADOS_DLSS);
    const auto dir=(root/"lib/Linux_x86_64/rel").wstring();
    const wchar_t* path=dir.c_str();
    NVSDK_NGX_FeatureCommonInfo info{};
    info.PathListInfo={&path,1};
    if(std::getenv("GLADOS_NGX_LOG")) {
      info.LoggingInfo.MinimumLoggingLevel=NVSDK_NGX_LOGGING_LEVEL_VERBOSE;
      info.LoggingInfo.LoggingCallback=[](const char* msg,NVSDK_NGX_Logging_Level,NVSDK_NGX_Feature){ std::cerr<<msg<<'\n'; };
    }
    Upscaler::check(NVSDK_NGX_VULKAN_Init_with_ProjectID("a37fe305-9849-45f2-b2e1-498d5dd39784",
      NVSDK_NGX_ENGINE_TYPE_CUSTOM,"16.0",root.wstring().c_str(),instance_,physicalDevice_,device_,
      vkGetInstanceProcAddr,vkGetDeviceProcAddr,&info),"NGX init");
    Upscaler::check(NVSDK_NGX_VULKAN_GetCapabilityParameters(&upscaler_->params),"capabilities");
    int available=0;
    upscaler_->params->Get(NVSDK_NGX_Parameter_SuperSampling_Available,&available);
    if(!available) {
      int code=0;
      upscaler_->params->Get(NVSDK_NGX_Parameter_SuperSampling_FeatureInitResult,&code);
      throw std::runtime_error("DLSS Super Resolution no disponible en NGX: "+std::to_string(unsigned(code)));
    }
  }
  auto& u=*upscaler_;
  u.quality=config_.dlss==1 ? NVSDK_NGX_PerfQuality_Value_MaxQuality :
    config_.dlss==2 ? NVSDK_NGX_PerfQuality_Value_Balanced : NVSDK_NGX_PerfQuality_Value_MaxPerf;
  unsigned maxW,maxH,minW,minH;
  float sharp;
  Upscaler::check(NGX_DLSS_GET_OPTIMAL_SETTINGS(u.params,extent_.width,extent_.height,u.quality,
    &internal_.width,&internal_.height,&maxW,&maxH,&minW,&minH,&sharp),"settings");
  if (!internal_.width || !internal_.height) throw std::runtime_error("Resolución DLSS no compatible");
  NVSDK_NGX_DLSS_Create_Params params{};
  params.Feature.InWidth=internal_.width; params.Feature.InHeight=internal_.height;
  params.Feature.InTargetWidth=extent_.width; params.Feature.InTargetHeight=extent_.height;
  params.Feature.InPerfQualityValue=u.quality;
  params.InFeatureCreateFlags=NVSDK_NGX_DLSS_Feature_Flags_MVLowRes|NVSDK_NGX_DLSS_Feature_Flags_IsHDR|
    NVSDK_NGX_DLSS_Feature_Flags_AutoExposure;
  auto cmd=beginOneShot();
  Upscaler::check(NGX_VULKAN_CREATE_DLSS_EXT1(device_,cmd,1,1,&u.feature,u.params,&params),"create");
  endOneShot(cmd);
#else
  throw std::runtime_error("Este ejecutable no incluye DLSS");
#endif
}

void RtRenderer::evaluateUpscaler(VkCommandBuffer cmd,float x,float y) {
#ifdef GLADOS_FSR3
  if(config_.fsr) {
    auto image=[](VkImage img,VkExtent2D size,VkFormat format,const wchar_t* name,bool write=false) {
      VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
      ci.format=format; ci.imageType=VK_IMAGE_TYPE_2D; ci.extent={size.width,size.height,1};
      ci.mipLevels=ci.arrayLayers=1; ci.samples=VK_SAMPLE_COUNT_1_BIT;
      ci.usage=VK_IMAGE_USAGE_SAMPLED_BIT|(write?VK_IMAGE_USAGE_STORAGE_BIT:0);
      return ffxGetResourceVK(img,ffxGetImageResourceDescriptionVK(img,ci),name,
        write?FFX_RESOURCE_STATE_UNORDERED_ACCESS:FFX_RESOURCE_STATE_COMPUTE_READ);
    };
    FfxFsr3UpscalerDispatchDescription d{};
    d.commandList=ffxGetCommandListVK(cmd);
    d.color=image(outputImage_,internal_,VK_FORMAT_R16G16B16A16_SFLOAT,L"Color");
    d.depth=image(depth_.image,internal_,VK_FORMAT_R32_SFLOAT,L"Depth");
    d.motionVectors=image(motion_.image,internal_,VK_FORMAT_R16G16_SFLOAT,L"Motion");
    d.output=image(resolved_.image,extent_,VK_FORMAT_R16G16B16A16_SFLOAT,L"Resolved",true);
    d.dilatedDepth=image(dilatedDepth_.image,internal_,VK_FORMAT_R32_SFLOAT,L"DilatedDepth",true);
    d.dilatedMotionVectors=image(dilatedMotion_.image,internal_,VK_FORMAT_R16G16_SFLOAT,L"DilatedMotion",true);
    d.reconstructedPrevNearestDepth=image(previousDepth_.image,internal_,VK_FORMAT_R32_UINT,L"Previous",true);
    d.renderSize={internal_.width,internal_.height}; d.upscaleSize={extent_.width,extent_.height};
    d.jitterOffset={x,y}; d.motionVectorScale={1,1}; d.frameTimeDelta=1000.f/60;
    d.preExposure=d.viewSpaceToMetersFactor=1; d.reset=!sampleIndex_;
    d.cameraNear=.001f; d.cameraFar=config_.distance; d.cameraFovAngleVertical=2*std::atan(1/config_.focal);
    Upscaler::verify(ffxFsr3UpscalerContextDispatch(&upscaler_->context,&d));
    if(!sampleIndex_) std::cerr<<"FSR 3: "<<internal_.width<<"x"<<internal_.height<<" -> "<<extent_.width<<"x"<<extent_.height<<'\n';
    return;
  }
#endif
#ifdef GLADOS_DLSS
  auto resource=[](VkImageView view,VkImage image,VkExtent2D size,VkFormat format,bool write=false){
    return NVSDK_NGX_Create_ImageView_Resource_VK(view,image,{VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1},
      format,size.width,size.height,write);
  };
  auto color=resource(outputView_,outputImage_,internal_,VK_FORMAT_R16G16B16A16_SFLOAT);
  auto depth=resource(depth_.view,depth_.image,internal_,VK_FORMAT_R32_SFLOAT);
  auto mv=resource(motion_.view,motion_.image,internal_,VK_FORMAT_R16G16_SFLOAT);
  auto target=resource(resolved_.view,resolved_.image,extent_,VK_FORMAT_R16G16B16A16_SFLOAT,true);
  NVSDK_NGX_VK_DLSS_Eval_Params params{};
  params.Feature.pInColor=&color;
  params.Feature.pInOutput=&target;
  params.pInDepth=&depth;
  params.pInMotionVectors=&mv;
  params.InJitterOffsetX=x; params.InJitterOffsetY=y;
  params.InReset=sampleIndex_==0;
  params.InMVScaleX=params.InMVScaleY=1.f;
  params.InPreExposure=params.InExposureScale=1.f;
  params.InRenderSubrectDimensions={internal_.width,internal_.height};
  Upscaler::check(NGX_VULKAN_EVALUATE_DLSS_EXT(cmd,upscaler_->feature,upscaler_->params,&params),"evaluate");
  if (!sampleIndex_) std::cerr<<"DLSS SR: "<<internal_.width<<"x"<<internal_.height<<" -> "<<extent_.width<<"x"<<extent_.height<<'\n';
#endif
}
namespace {

PFN_vkGetBufferDeviceAddressKHR pfnGetBufferDeviceAddress = nullptr;
PFN_vkCreateAccelerationStructureKHR pfnCreateAccelerationStructure = nullptr;
PFN_vkDestroyAccelerationStructureKHR pfnDestroyAccelerationStructure = nullptr;
PFN_vkGetAccelerationStructureBuildSizesKHR pfnGetAccelerationStructureBuildSizes = nullptr;
PFN_vkGetAccelerationStructureDeviceAddressKHR pfnGetAccelerationStructureAddress = nullptr;
PFN_vkCmdBuildAccelerationStructuresKHR pfnCmdBuildAccelerationStructures = nullptr;
PFN_vkCmdTraceRaysKHR pfnCmdTraceRays = nullptr;

[[noreturn]] void fail(const char* operation, VkResult result) {
  throw std::runtime_error(std::string(operation) + " failed: " +
                           std::to_string(static_cast<int>(result)));
}

void checkResult(VkResult result, const char* operation) {
  if (result != VK_SUCCESS) fail(operation, result);
}

VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT,
    const VkDebugUtilsMessengerCallbackDataEXT* data, void*) {
  if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
    std::cerr << "[Vulkan] " << data->pMessage << '\n';
  return VK_FALSE;
}

VkResult createDebugMessenger(VkInstance instance,
                              const VkDebugUtilsMessengerCreateInfoEXT* info,
                              VkDebugUtilsMessengerEXT* out) {
  auto fn = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
      vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
  return fn ? fn(instance, info, nullptr, out) : VK_ERROR_EXTENSION_NOT_PRESENT;
}

void destroyDebugMessenger(VkInstance instance, VkDebugUtilsMessengerEXT messenger) {
  auto fn = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
      vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"));
  if (fn) fn(instance, messenger, nullptr);
}

std::vector<std::uint32_t> readSpirv(const char* path) {
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  if (!file) throw std::runtime_error(std::string("Cannot open shader: ") + path);
  const auto size = static_cast<std::size_t>(file.tellg());
  if (size % sizeof(std::uint32_t) != 0) throw std::runtime_error("Invalid SPIR-V size");
  std::vector<std::uint32_t> code(size / sizeof(std::uint32_t));
  file.seekg(0);
  file.read(reinterpret_cast<char*>(code.data()), static_cast<std::streamsize>(size));
  return code;
}

std::string shaderPath(const char* name) {
  const char* directory = std::getenv("GLADOS_SHADER_DIR");
  std::string path = directory ? directory : GLADOS_SHADER_DIR;
  return path + "/" + name;
}

VkImageView makeImageView(VkDevice device, VkImage image, VkFormat format,
                          VkImageAspectFlags aspect) {
  VkImageViewCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
  info.image = image;
  info.viewType = VK_IMAGE_VIEW_TYPE_2D;
  info.format = format;
  info.subresourceRange = {aspect, 0, 1, 0, 1};
  VkImageView view = VK_NULL_HANDLE;
  checkResult(vkCreateImageView(device, &info, nullptr, &view), "vkCreateImageView");
  return view;
}

} // namespace

RtRenderer::RtRenderer(GLFWwindow* window, const RendererConfig& config)
    : window_(window), config_(config) {
  if (!window_) throw std::runtime_error("RtRenderer needs a GLFW window");
  createInstance();
  createSurface();
  selectPhysicalDevice();
  createDevice();
  createAllocatorState();
  createSwapchain();
  createCommandResources();
  createOutputImages();
  createDescriptors();
  createRayTracingPipeline();
  createTemporalDenoiser();
  createTriangleFallbackScene();
}

RtRenderer::~RtRenderer() {
  if (device_ != VK_NULL_HANDLE) vkDeviceWaitIdle(device_);
  destroySceneResources();
  destroySwapchainResources();
#ifdef GLADOS_DLSS
  if(upscaler_) {
    NVSDK_NGX_VULKAN_DestroyParameters(upscaler_->params);
    NVSDK_NGX_VULKAN_Shutdown1(device_);
    delete upscaler_;
  }
#endif
  for (auto& frame : frames_) {
    vkDestroyFence(device_, frame.fence, nullptr);
    vkDestroySemaphore(device_, frame.imageAvailable, nullptr);
    vkDestroySemaphore(device_, frame.renderFinished, nullptr);
    vkDestroyCommandPool(device_, frame.commandPool, nullptr);
  }
  if (uploadPool_) vkDestroyCommandPool(device_, uploadPool_, nullptr);
  if (timestampQueryPool_) vkDestroyQueryPool(device_, timestampQueryPool_, nullptr);
  if (denoisePipeline_) vkDestroyPipeline(device_, denoisePipeline_, nullptr);
  if (denoisePipelineLayout_) vkDestroyPipelineLayout(device_, denoisePipelineLayout_, nullptr);
  if (rtPipeline_) vkDestroyPipeline(device_, rtPipeline_, nullptr);
  if (rtPipelineLayout_) vkDestroyPipelineLayout(device_, rtPipelineLayout_, nullptr);
  if (descriptorPool_) vkDestroyDescriptorPool(device_, descriptorPool_, nullptr);
  if (rtSetLayout_) vkDestroyDescriptorSetLayout(device_, rtSetLayout_, nullptr);
  if (linearSampler_) vkDestroySampler(device_, linearSampler_, nullptr);
  if (device_) vkDestroyDevice(device_, nullptr);
  if (debugMessenger_) destroyDebugMessenger(instance_, debugMessenger_);
  if (surface_) vkDestroySurfaceKHR(instance_, surface_, nullptr);
  if (instance_) vkDestroyInstance(instance_, nullptr);
}

void RtRenderer::check(VkResult result, const char* operation) const {
  checkResult(result, operation);
}

void RtRenderer::createInstance() {
  std::uint32_t count = 0;
  check(vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr),
        "vkEnumerateInstanceExtensionProperties");
  std::vector<VkExtensionProperties> extensions(count);
  check(vkEnumerateInstanceExtensionProperties(nullptr, &count, extensions.data()),
        "vkEnumerateInstanceExtensionProperties");
  auto hasExtension = [&](const char* name) {
    return std::any_of(extensions.begin(), extensions.end(),
                       [&](const auto& e) { return std::strcmp(e.extensionName, name) == 0; });
  };

  std::uint32_t glfwCount = 0;
  const char** glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwCount);
  if (!glfwExtensions) throw std::runtime_error("GLFW could not provide Vulkan extensions");
  std::vector<const char*> enabled(glfwExtensions, glfwExtensions + glfwCount);
  if (config_.enableValidation && hasExtension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME))
    enabled.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

  VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
  app.pApplicationName = "Glados Vulkan RT";
  app.applicationVersion = VK_MAKE_VERSION(16, 0, 0);
  app.pEngineName = "Glados";
  app.engineVersion = VK_MAKE_VERSION(16, 0, 0);
  app.apiVersion = VK_API_VERSION_1_3;

  VkInstanceCreateInfo info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
  info.pApplicationInfo = &app;
  info.enabledExtensionCount = static_cast<std::uint32_t>(enabled.size());
  info.ppEnabledExtensionNames = enabled.data();
  const char* layer = "VK_LAYER_KHRONOS_validation";
  if (config_.enableValidation) {
    std::uint32_t layerCount = 0;
    vkEnumerateInstanceLayerProperties(&layerCount, nullptr);
    std::vector<VkLayerProperties> layers(layerCount);
    vkEnumerateInstanceLayerProperties(&layerCount, layers.data());
    const bool present = std::any_of(layers.begin(), layers.end(), [&](const auto& l) {
      return std::strcmp(l.layerName, layer) == 0;
    });
    if (present) {
      info.enabledLayerCount = 1;
      info.ppEnabledLayerNames = &layer;
    }
  }
  VkDebugUtilsMessengerCreateInfoEXT debug{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
  debug.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                          VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
  debug.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                      VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                      VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
  debug.pfnUserCallback = debugCallback;
  if (config_.enableValidation && hasExtension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME))
    info.pNext = &debug;
  check(vkCreateInstance(&info, nullptr, &instance_), "vkCreateInstance");
  if (info.pNext) createDebugMessenger(instance_, &debug, &debugMessenger_);
}

void RtRenderer::createSurface() {
  check(glfwCreateWindowSurface(instance_, window_, nullptr, &surface_),
        "glfwCreateWindowSurface");
}

void RtRenderer::selectPhysicalDevice() {
  std::uint32_t count = 0;
  check(vkEnumeratePhysicalDevices(instance_, &count, nullptr), "vkEnumeratePhysicalDevices");
  if (!count) throw std::runtime_error("No Vulkan GPU found");
  std::vector<VkPhysicalDevice> devices(count);
  check(vkEnumeratePhysicalDevices(instance_, &count, devices.data()), "vkEnumeratePhysicalDevices");

  for (auto candidate : devices) {
    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(candidate, &props);
    std::uint32_t familyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, nullptr);
    std::vector<VkQueueFamilyProperties> families(familyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, families.data());
    std::optional<std::uint32_t> graphics, present;
    for (std::uint32_t i = 0; i < familyCount; ++i) {
      if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) graphics = i;
      VkBool32 canPresent = VK_FALSE;
      vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface_, &canPresent);
      if (canPresent) present = i;
    }
    if (!graphics || !present) continue;

    std::uint32_t extCount = 0;
    vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extCount, nullptr);
    std::vector<VkExtensionProperties> ext(extCount);
    vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extCount, ext.data());
    std::set<std::string> required = {
      VK_KHR_SWAPCHAIN_EXTENSION_NAME,
      VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
      VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME,
      VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME,
      VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME
    };
    if(config_.dlss) required.insert({"VK_NVX_binary_import","VK_NVX_image_view_handle","VK_KHR_push_descriptor"});
    bool supported = true;
    for (const auto& name : required)
      supported &= std::any_of(ext.begin(), ext.end(), [&](const auto& e) {
        return name == e.extensionName;
      });
    if (!supported) continue;
    VkPhysicalDeviceSynchronization2Features sync{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES};
    VkPhysicalDeviceBufferDeviceAddressFeatures addr{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES,&sync};
    VkPhysicalDeviceAccelerationStructureFeaturesKHR accel{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR,&addr};
    VkPhysicalDeviceRayTracingPipelineFeaturesKHR rt{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR,&accel};
    VkPhysicalDeviceFeatures2 features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,&rt};
    vkGetPhysicalDeviceFeatures2(candidate,&features);
    if (props.apiVersion < VK_API_VERSION_1_3 || !rt.rayTracingPipeline || !accel.accelerationStructure ||
        !addr.bufferDeviceAddress || !sync.synchronization2) continue;
    physicalDevice_ = candidate;
    graphicsFamily_ = *graphics;
    presentFamily_ = *present;
    rayTracingSupported_ = true;
    std::cerr << "Glados Vulkan RT GPU: " << props.deviceName << '\n';
    break;
  }
  if (!rayTracingSupported_)
    throw std::runtime_error("No GPU with VK_KHR_ray_tracing_pipeline found");
}

void RtRenderer::createDevice() {
  float priority = 1.0f;
  std::vector<VkDeviceQueueCreateInfo> queues;
  std::set<std::uint32_t> families{graphicsFamily_, presentFamily_};
  for (auto family : families) {
    VkDeviceQueueCreateInfo queue{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queue.queueFamilyIndex = family;
    queue.queueCount = 1;
    queue.pQueuePriorities = &priority;
    queues.push_back(queue);
  }

  VkPhysicalDeviceBufferDeviceAddressFeatures bda{
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES};
  bda.bufferDeviceAddress = VK_TRUE;
  VkPhysicalDeviceAccelerationStructureFeaturesKHR as{
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR};
  as.accelerationStructure = VK_TRUE;
  as.pNext = &bda;
  VkPhysicalDeviceRayTracingPipelineFeaturesKHR rt{
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR};
  rt.rayTracingPipeline = VK_TRUE;
  rt.pNext = &as;
  VkPhysicalDeviceSynchronization2Features sync2{
    VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES};
  sync2.synchronization2 = VK_TRUE;
  bda.pNext = &sync2;

  std::vector<const char*> extensions = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME, VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
    VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME, VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME,
    VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME
  };
  if(config_.dlss) extensions.insert(extensions.end(),{"VK_NVX_binary_import","VK_NVX_image_view_handle","VK_KHR_push_descriptor"});
  VkDeviceCreateInfo info{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
  VkPhysicalDeviceFeatures enabled{};
  enabled.shaderStorageImageExtendedFormats=VK_TRUE;
  info.pEnabledFeatures=&enabled;
  info.pNext = &rt;
  info.queueCreateInfoCount = static_cast<std::uint32_t>(queues.size());
  info.pQueueCreateInfos = queues.data();
  info.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
  info.ppEnabledExtensionNames = extensions.data();
  check(vkCreateDevice(physicalDevice_, &info, nullptr, &device_), "vkCreateDevice");
  vkGetDeviceQueue(device_, graphicsFamily_, 0, &graphicsQueue_);
  vkGetDeviceQueue(device_, presentFamily_, 0, &presentQueue_);

  pfnGetBufferDeviceAddress = reinterpret_cast<PFN_vkGetBufferDeviceAddressKHR>(
      vkGetDeviceProcAddr(device_, "vkGetBufferDeviceAddressKHR"));
  pfnCreateAccelerationStructure = reinterpret_cast<PFN_vkCreateAccelerationStructureKHR>(
      vkGetDeviceProcAddr(device_, "vkCreateAccelerationStructureKHR"));
  pfnDestroyAccelerationStructure = reinterpret_cast<PFN_vkDestroyAccelerationStructureKHR>(
      vkGetDeviceProcAddr(device_, "vkDestroyAccelerationStructureKHR"));
  pfnGetAccelerationStructureBuildSizes = reinterpret_cast<PFN_vkGetAccelerationStructureBuildSizesKHR>(
      vkGetDeviceProcAddr(device_, "vkGetAccelerationStructureBuildSizesKHR"));
  pfnGetAccelerationStructureAddress = reinterpret_cast<PFN_vkGetAccelerationStructureDeviceAddressKHR>(
      vkGetDeviceProcAddr(device_, "vkGetAccelerationStructureDeviceAddressKHR"));
  pfnCmdBuildAccelerationStructures = reinterpret_cast<PFN_vkCmdBuildAccelerationStructuresKHR>(
      vkGetDeviceProcAddr(device_, "vkCmdBuildAccelerationStructuresKHR"));
  pfnCmdTraceRays = reinterpret_cast<PFN_vkCmdTraceRaysKHR>(
      vkGetDeviceProcAddr(device_, "vkCmdTraceRaysKHR"));
  if (!pfnCmdTraceRays || !pfnCmdBuildAccelerationStructures)
    throw std::runtime_error("Ray tracing entry points are unavailable");
}

void RtRenderer::createAllocatorState() {
  vkGetPhysicalDeviceMemoryProperties(physicalDevice_, &memoryProperties_);
  VkPhysicalDeviceProperties2 properties{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
  rtProperties_ = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_PROPERTIES_KHR};
  properties.pNext = &rtProperties_;
  vkGetPhysicalDeviceProperties2(physicalDevice_, &properties);
}

std::uint32_t RtRenderer::findMemoryType(std::uint32_t bits,
                                         VkMemoryPropertyFlags properties) const {
  for (std::uint32_t i = 0; i < memoryProperties_.memoryTypeCount; ++i)
    if ((bits & (1u << i)) &&
        (memoryProperties_.memoryTypes[i].propertyFlags & properties) == properties)
      return i;
  throw std::runtime_error("No compatible Vulkan memory type");
}

RtRenderer::Buffer RtRenderer::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage,
                                            VkMemoryPropertyFlags properties,
                                            VkMemoryAllocateFlags flags) {
  Buffer result{};
  result.size = size;
  VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
  info.size = size;
  info.usage = usage;
  info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  check(vkCreateBuffer(device_, &info, nullptr, &result.handle), "vkCreateBuffer");
  VkMemoryRequirements requirements{};
  vkGetBufferMemoryRequirements(device_, result.handle, &requirements);
  VkMemoryAllocateFlagsInfo flagsInfo{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO};
  flagsInfo.flags = flags;
  VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
  allocation.allocationSize = requirements.size;
  allocation.memoryTypeIndex = findMemoryType(requirements.memoryTypeBits, properties);
  if (flags) allocation.pNext = &flagsInfo;
  check(vkAllocateMemory(device_, &allocation, nullptr, &result.memory), "vkAllocateMemory");
  check(vkBindBufferMemory(device_, result.handle, result.memory, 0), "vkBindBufferMemory");
  if (flags & VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT)
    result.address = addressOf(result.handle);
  return result;
}

void RtRenderer::destroyBuffer(Buffer& buffer) {
  if (buffer.handle) vkDestroyBuffer(device_, buffer.handle, nullptr);
  if (buffer.memory) vkFreeMemory(device_, buffer.memory, nullptr);
  buffer = {};
}

VkDeviceAddress RtRenderer::addressOf(VkBuffer buffer) const {
  VkBufferDeviceAddressInfo info{VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO};
  info.buffer = buffer;
  return pfnGetBufferDeviceAddress(device_, &info);
}

void RtRenderer::uploadBuffer(const void* data, VkDeviceSize size, Buffer& dst) {
  Buffer staging = createBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
  void* mapped = nullptr;
  check(vkMapMemory(device_, staging.memory, 0, size, 0, &mapped), "vkMapMemory");
  std::memcpy(mapped, data, static_cast<std::size_t>(size));
  vkUnmapMemory(device_, staging.memory);
  VkCommandBuffer command = beginOneShot();
  VkBufferCopy copy{0, 0, size};
  vkCmdCopyBuffer(command, staging.handle, dst.handle, 1, &copy);
  endOneShot(command);
  destroyBuffer(staging);
}

VkCommandBuffer RtRenderer::beginOneShot() {
  VkCommandBufferAllocateInfo allocation{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
  allocation.commandPool = uploadPool_;
  allocation.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  allocation.commandBufferCount = 1;
  VkCommandBuffer command = VK_NULL_HANDLE;
  check(vkAllocateCommandBuffers(device_, &allocation, &command), "vkAllocateCommandBuffers");
  VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  check(vkBeginCommandBuffer(command, &begin), "vkBeginCommandBuffer");
  return command;
}

void RtRenderer::endOneShot(VkCommandBuffer command) {
  check(vkEndCommandBuffer(command), "vkEndCommandBuffer");
  VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
  submit.commandBufferCount = 1;
  submit.pCommandBuffers = &command;
  check(vkQueueSubmit(graphicsQueue_, 1, &submit, VK_NULL_HANDLE), "vkQueueSubmit");
  check(vkQueueWaitIdle(graphicsQueue_), "vkQueueWaitIdle");
  vkFreeCommandBuffers(device_, uploadPool_, 1, &command);
}

void RtRenderer::createSwapchain() {
  VkSurfaceCapabilitiesKHR caps{};
  check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice_, surface_, &caps),
        "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
  std::uint32_t count = 0;
  vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &count, nullptr);
  std::vector<VkSurfaceFormatKHR> formats(count);
  vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &count, formats.data());
  auto format = std::find_if(formats.begin(), formats.end(), [](const auto& f) {
    return f.format == VK_FORMAT_B8G8R8A8_SRGB && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
  });
  if (format == formats.end()) format = formats.begin();
  swapchainFormat_ = format->format;
  extent_ = caps.currentExtent.width == 0xffffffffu
              ? VkExtent2D{config_.width, config_.height} : caps.currentExtent;
  const std::uint32_t imageCount = std::min(caps.maxImageCount ? caps.maxImageCount : 3u,
                                            std::max(caps.minImageCount + 1, 2u));
  VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
  info.surface = surface_;
  info.minImageCount = imageCount;
  info.imageFormat = swapchainFormat_;
  info.imageColorSpace = format->colorSpace;
  info.imageExtent = extent_;
  info.imageArrayLayers = 1;
  info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
  const std::uint32_t families[] = {graphicsFamily_, presentFamily_};
  if (graphicsFamily_ != presentFamily_) {
    info.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
    info.queueFamilyIndexCount = 2;
    info.pQueueFamilyIndices = families;
  } else info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
  info.preTransform = caps.currentTransform;
  info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
  info.presentMode = VK_PRESENT_MODE_FIFO_KHR;
  info.clipped = VK_TRUE;
  check(vkCreateSwapchainKHR(device_, &info, nullptr, &swapchain_), "vkCreateSwapchainKHR");
  check(vkGetSwapchainImagesKHR(device_, swapchain_, &count, nullptr), "vkGetSwapchainImagesKHR");
  swapchainImages_.resize(count);
  check(vkGetSwapchainImagesKHR(device_, swapchain_, &count, swapchainImages_.data()),
        "vkGetSwapchainImagesKHR");
  for (auto image : swapchainImages_)
    swapchainViews_.push_back(makeImageView(device_, image, swapchainFormat_,
                                            VK_IMAGE_ASPECT_COLOR_BIT));
  swapchainInitialized_.assign(swapchainImages_.size(), false);
}

void RtRenderer::createCommandResources() {
  VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
  pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
  pool.queueFamilyIndex = graphicsFamily_;
  check(vkCreateCommandPool(device_, &pool, nullptr, &uploadPool_), "vkCreateCommandPool");
  frames_.resize(config_.maxFramesInFlight);
  for (auto& frame : frames_) {
    check(vkCreateCommandPool(device_, &pool, nullptr, &frame.commandPool), "vkCreateCommandPool");
    VkCommandBufferAllocateInfo allocation{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    allocation.commandPool = frame.commandPool;
    allocation.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocation.commandBufferCount = 1;
    check(vkAllocateCommandBuffers(device_, &allocation, &frame.commandBuffer),
          "vkAllocateCommandBuffers");
    VkSemaphoreCreateInfo semaphore{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    check(vkCreateSemaphore(device_, &semaphore, nullptr, &frame.imageAvailable), "vkCreateSemaphore");
    check(vkCreateSemaphore(device_, &semaphore, nullptr, &frame.renderFinished), "vkCreateSemaphore");
    VkFenceCreateInfo fence{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    check(vkCreateFence(device_, &fence, nullptr, &frame.fence), "vkCreateFence");
  }
}

void RtRenderer::createOutputImages() {
  initUpscaler();
  sampleIndex_=0;
  if (linearSampler_) vkDestroySampler(device_, linearSampler_, nullptr);
  auto createImage = [&](VkImage& image, VkDeviceMemory& memory, VkImageView& view, VkExtent2D size,
                         VkFormat format=VK_FORMAT_R16G16B16A16_SFLOAT) {
    VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = format;
    info.extent = {size.width, size.height, 1};
    info.mipLevels = 1; info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.tiling = VK_IMAGE_TILING_OPTIMAL;
    info.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                 VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    check(vkCreateImage(device_, &info, nullptr, &image), "vkCreateImage");
    VkMemoryRequirements req{};
    vkGetImageMemoryRequirements(device_, image, &req);
    VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocation.allocationSize = req.size;
    allocation.memoryTypeIndex = findMemoryType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    check(vkAllocateMemory(device_, &allocation, nullptr, &memory), "vkAllocateMemory");
    check(vkBindImageMemory(device_, image, memory, 0), "vkBindImageMemory");
    view = makeImageView(device_, image, format, VK_IMAGE_ASPECT_COLOR_BIT);
  };
  createImage(outputImage_, outputMemory_, outputView_,internal_);
  const VkExtent2D single{1,1};
  createImage(historyImage_, historyMemory_, historyView_,upscaler_?single:internal_);
  createImage(depth_.image,depth_.memory,depth_.view,upscaler_?internal_:single,VK_FORMAT_R32_SFLOAT);
  createImage(motion_.image,motion_.memory,motion_.view,upscaler_?internal_:single,VK_FORMAT_R16G16_SFLOAT);
  if(upscaler_) createImage(resolved_.image,resolved_.memory,resolved_.view,extent_);
  if(config_.fsr) {
    createImage(dilatedDepth_.image,dilatedDepth_.memory,dilatedDepth_.view,internal_,VK_FORMAT_R32_SFLOAT);
    createImage(dilatedMotion_.image,dilatedMotion_.memory,dilatedMotion_.view,internal_,VK_FORMAT_R16G16_SFLOAT);
    createImage(previousDepth_.image,previousDepth_.memory,previousDepth_.view,internal_,VK_FORMAT_R32_UINT);
  }
  outputInitialized_ = false;
  historyInitialized_ = false;
  VkSamplerCreateInfo sampler{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
  sampler.magFilter = sampler.minFilter = VK_FILTER_LINEAR;
  sampler.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
  sampler.addressModeU = sampler.addressModeV = sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
  check(vkCreateSampler(device_, &sampler, nullptr, &linearSampler_), "vkCreateSampler");
  if (rtSet_) updateImages();
}

void RtRenderer::createDescriptors() {
  std::array<VkDescriptorSetLayoutBinding, 6> bindings{};
  for (unsigned i:{4u,5u}) bindings[i]={i,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,1,VK_SHADER_STAGE_RAYGEN_BIT_KHR};
  bindings[0] = {0, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1,
                 VK_SHADER_STAGE_RAYGEN_BIT_KHR | VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR};
  bindings[1] = {1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_RAYGEN_BIT_KHR | VK_SHADER_STAGE_COMPUTE_BIT};
  bindings[3] = {3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR};
  bindings[2] = {2, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1,
                 VK_SHADER_STAGE_RAYGEN_BIT_KHR | VK_SHADER_STAGE_COMPUTE_BIT};
  VkDescriptorSetLayoutCreateInfo layout{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
  layout.bindingCount = static_cast<std::uint32_t>(bindings.size());
  layout.pBindings = bindings.data();
  check(vkCreateDescriptorSetLayout(device_, &layout, nullptr, &rtSetLayout_),
        "vkCreateDescriptorSetLayout");
  std::array<VkDescriptorPoolSize, 3> sizes = {
    VkDescriptorPoolSize{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1},
    VkDescriptorPoolSize{VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1},
    VkDescriptorPoolSize{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 4}
  };
  VkDescriptorPoolCreateInfo pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
  pool.maxSets = 1; pool.poolSizeCount = static_cast<std::uint32_t>(sizes.size());
  pool.pPoolSizes = sizes.data();
  check(vkCreateDescriptorPool(device_, &pool, nullptr, &descriptorPool_), "vkCreateDescriptorPool");
  VkDescriptorSetAllocateInfo allocation{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
  allocation.descriptorPool = descriptorPool_;
  allocation.descriptorSetCount = 1;
  allocation.pSetLayouts = &rtSetLayout_;
  check(vkAllocateDescriptorSets(device_, &allocation, &rtSet_), "vkAllocateDescriptorSets");
  updateImages();
}
void RtRenderer::updateImages() {
  VkDescriptorImageInfo output{VK_NULL_HANDLE, outputView_, VK_IMAGE_LAYOUT_GENERAL};
  VkDescriptorImageInfo history{linearSampler_, historyView_, VK_IMAGE_LAYOUT_GENERAL};
  VkDescriptorImageInfo depth{VK_NULL_HANDLE,depth_.view,VK_IMAGE_LAYOUT_GENERAL};
  VkDescriptorImageInfo motion{VK_NULL_HANDLE,motion_.view,VK_IMAGE_LAYOUT_GENERAL};
  VkWriteDescriptorSet writes[4]{};
  writes[2]={VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,nullptr,rtSet_,4,0,1,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,&depth,nullptr,nullptr};
  writes[3]={VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,nullptr,rtSet_,5,0,1,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,&motion,nullptr,nullptr};
  writes[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, rtSet_, 1, 0, 1,
              VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, &output, nullptr, nullptr};
  writes[1] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, rtSet_, 2, 0, 1,
              VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, &history, nullptr, nullptr};
  vkUpdateDescriptorSets(device_, 4, writes, 0, nullptr);
}

VkShaderModule RtRenderer::loadShader(const char* file) const {
  const auto code = readSpirv(file);
  VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
  info.codeSize = code.size() * sizeof(std::uint32_t);
  info.pCode = code.data();
  VkShaderModule module = VK_NULL_HANDLE;
  check(vkCreateShaderModule(device_, &info, nullptr, &module), "vkCreateShaderModule");
  return module;
}

void RtRenderer::createRayTracingPipeline() {
  const auto raygenPath = shaderPath("raygen.rgen.spv");
  const auto missPath = shaderPath("miss.rmiss.spv");
  const auto chitPath = shaderPath("closesthit.rchit.spv");
  const auto anyhitPath = shaderPath("anyhit.rahit.spv");
  const auto raygen = loadShader(raygenPath.c_str());
  const auto miss = loadShader(missPath.c_str());
  const auto chit = loadShader(chitPath.c_str());
  const auto anyhit = loadShader(anyhitPath.c_str());
  std::array<VkPipelineShaderStageCreateInfo, 4> stages{};
  stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0,
               VK_SHADER_STAGE_RAYGEN_BIT_KHR, raygen, "main"};
  stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0,
               VK_SHADER_STAGE_MISS_BIT_KHR, miss, "main"};
  stages[2] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0,
               VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR, chit, "main"};
  stages[3] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0,
               VK_SHADER_STAGE_ANY_HIT_BIT_KHR, anyhit, "main"};
  std::array<VkRayTracingShaderGroupCreateInfoKHR, 3> groups{};
  groups[0] = {VK_STRUCTURE_TYPE_RAY_TRACING_SHADER_GROUP_CREATE_INFO_KHR, nullptr,
               VK_RAY_TRACING_SHADER_GROUP_TYPE_GENERAL_KHR, 0, VK_SHADER_UNUSED_KHR,
               VK_SHADER_UNUSED_KHR, VK_SHADER_UNUSED_KHR};
  groups[1] = {VK_STRUCTURE_TYPE_RAY_TRACING_SHADER_GROUP_CREATE_INFO_KHR, nullptr,
               VK_RAY_TRACING_SHADER_GROUP_TYPE_GENERAL_KHR, 1, VK_SHADER_UNUSED_KHR,
               VK_SHADER_UNUSED_KHR, VK_SHADER_UNUSED_KHR};
  groups[2] = {VK_STRUCTURE_TYPE_RAY_TRACING_SHADER_GROUP_CREATE_INFO_KHR, nullptr,
               VK_RAY_TRACING_SHADER_GROUP_TYPE_TRIANGLES_HIT_GROUP_KHR, VK_SHADER_UNUSED_KHR,
               2, 3, VK_SHADER_UNUSED_KHR};
  VkPushConstantRange push{VK_SHADER_STAGE_RAYGEN_BIT_KHR, 0, sizeof(float) * 9};
  VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
  layout.setLayoutCount = 1; layout.pSetLayouts = &rtSetLayout_;
  layout.pushConstantRangeCount = 1; layout.pPushConstantRanges = &push;
  check(vkCreatePipelineLayout(device_, &layout, nullptr, &rtPipelineLayout_),
        "vkCreatePipelineLayout");
  VkRayTracingPipelineCreateInfoKHR pipeline{VK_STRUCTURE_TYPE_RAY_TRACING_PIPELINE_CREATE_INFO_KHR};
  pipeline.stageCount = static_cast<std::uint32_t>(stages.size());
  pipeline.pStages = stages.data();
  pipeline.groupCount = static_cast<std::uint32_t>(groups.size());
  pipeline.pGroups = groups.data();
  pipeline.maxPipelineRayRecursionDepth = 1;
  pipeline.layout = rtPipelineLayout_;
  auto create = reinterpret_cast<PFN_vkCreateRayTracingPipelinesKHR>(
      vkGetDeviceProcAddr(device_, "vkCreateRayTracingPipelinesKHR"));
  check(create(device_, VK_NULL_HANDLE, VK_NULL_HANDLE, 1, &pipeline, nullptr, &rtPipeline_),
        "vkCreateRayTracingPipelinesKHR");

  const std::uint32_t handleSize = rtProperties_.shaderGroupHandleSize;
  const std::uint32_t stride = (handleSize + rtProperties_.shaderGroupHandleAlignment - 1) /
                               rtProperties_.shaderGroupHandleAlignment *
                               rtProperties_.shaderGroupHandleAlignment;
  // `shaderGroupBaseAlignment` aligns the start of every SBT region. On
  // Turing it is commonly 64 bytes while the handle stride is 32 bytes.
  const std::uint32_t regionAlignment = rtProperties_.shaderGroupBaseAlignment;
  const VkDeviceSize sbtSize = static_cast<VkDeviceSize>(regionAlignment) * groups.size();
  sbtBuffer_ = createBuffer(sbtSize, VK_BUFFER_USAGE_SHADER_BINDING_TABLE_BIT_KHR |
                            VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                            VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                            VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT);
  std::vector<std::uint8_t> handles(handleSize * groups.size());
  auto getHandles = reinterpret_cast<PFN_vkGetRayTracingShaderGroupHandlesKHR>(
      vkGetDeviceProcAddr(device_, "vkGetRayTracingShaderGroupHandlesKHR"));
  check(getHandles(device_, rtPipeline_, 0, static_cast<std::uint32_t>(groups.size()),
                   handles.size(), handles.data()), "vkGetRayTracingShaderGroupHandlesKHR");
  void* mapped = nullptr;
  check(vkMapMemory(device_, sbtBuffer_.memory, 0, sbtSize, 0, &mapped), "vkMapMemory");
  for (std::size_t i = 0; i < groups.size(); ++i)
    std::memcpy(static_cast<std::uint8_t*>(mapped) + regionAlignment * i,
                handles.data() + handleSize * i, handleSize);
  vkUnmapMemory(device_, sbtBuffer_.memory);
  raygenRegion_ = {sbtBuffer_.address, stride, stride};
  missRegion_ = {sbtBuffer_.address + regionAlignment, stride, stride};
  hitRegion_ = {sbtBuffer_.address + regionAlignment * 2, stride, stride};
  callableRegion_ = {};
  vkDestroyShaderModule(device_, raygen, nullptr);
  vkDestroyShaderModule(device_, miss, nullptr);
  vkDestroyShaderModule(device_, chit, nullptr);
  vkDestroyShaderModule(device_, anyhit, nullptr);
}

void RtRenderer::createTemporalDenoiser() {
  const auto temporalPath = shaderPath("temporal.comp.spv");
  const auto shader = loadShader(temporalPath.c_str());
  VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
  layout.setLayoutCount = 1; layout.pSetLayouts = &rtSetLayout_;
  check(vkCreatePipelineLayout(device_, &layout, nullptr, &denoisePipelineLayout_),
        "vkCreatePipelineLayout");
  VkComputePipelineCreateInfo info{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
  info.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0,
                VK_SHADER_STAGE_COMPUTE_BIT, shader, "main"};
  info.layout = denoisePipelineLayout_;
  check(vkCreateComputePipelines(device_, VK_NULL_HANDLE, 1, &info, nullptr, &denoisePipeline_),
        "vkCreateComputePipelines");
  vkDestroyShaderModule(device_, shader, nullptr);
}

void RtRenderer::createTriangleFallbackScene() {
  // A minimal BLAS/TLAS keeps the executable self-testable before the editor bridge is wired.
  Scene scene;
  Mesh triangle;
  triangle.vertices = {{{-0.8f, -0.8f, 0.f}, {0, 0, 1}, {0, 0}},
                       {{ 0.8f, -0.8f, 0.f}, {0, 0, 1}, {1, 0}},
                       {{ 0.0f,  0.8f, 0.f}, {0, 0, 1}, {0.5f, 1}}};
  triangle.indices = {0, 1, 2};
  scene.meshes.push_back(std::move(triangle));
  scene.instances.push_back({});
  uploadScene(scene);
}

void RtRenderer::uploadScene(const Scene& scene) {
  vkDeviceWaitIdle(device_);
  destroySceneResources();
  historyInitialized_ = false;
  struct Face { float x,y,z; std::uint32_t color; };
  std::vector<Face> faces;
  auto& offsets=faceOffsets_;
  offsets.clear();
  for (const auto& mesh : scene.meshes) {
    offsets.push_back(faces.size());
    for (size_t i=0;i+2<mesh.indices.size();i+=3) {
      const auto* a=mesh.vertices.at(mesh.indices[i]).position;
      const auto* b=mesh.vertices.at(mesh.indices[i+1]).position;
      const auto* c=mesh.vertices.at(mesh.indices[i+2]).position;
      const float x=b[0]-a[0],y=b[1]-a[1],z=b[2]-a[2];
      const float u=c[0]-a[0],v=c[1]-a[1],w=c[2]-a[2];
      faces.push_back({y*w-z*v,z*u-x*w,x*v-y*u,mesh.colors.empty()?0xb8a080u:mesh.colors.at(i/3)});
    }
  }
  const VkDeviceSize bytes=faces.size()*sizeof(Face);
  auto faceBuffer=createBuffer(bytes,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,
    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,0);
  uploadBuffer(faces.data(),bytes,faceBuffer);
  meshBuffers_.push_back(faceBuffer);
  VkDescriptorBufferInfo faceInfo{faceBuffer.handle,0,bytes};
  VkWriteDescriptorSet faceWrite{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,nullptr,rtSet_,3,0,1,
    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,nullptr,&faceInfo,nullptr};
  vkUpdateDescriptorSets(device_,1,&faceWrite,0,nullptr);
  for (const auto& mesh : scene.meshes) {
    const VkDeviceSize vertexSize = mesh.vertices.size() * sizeof(Vertex);
    const VkDeviceSize indexSize = mesh.indices.size() * sizeof(std::uint32_t);
    Buffer vertex = createBuffer(vertexSize,
      VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
      VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT);
    Buffer index = createBuffer(indexSize,
      VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
      VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT);
    uploadBuffer(mesh.vertices.data(), vertexSize, vertex);
    uploadBuffer(mesh.indices.data(), indexSize, index);
    meshBuffers_.push_back(vertex);
    meshBuffers_.push_back(index);

    VkAccelerationStructureGeometryTrianglesDataKHR triangles{
      VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR};
    triangles.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
    triangles.vertexData.deviceAddress = vertex.address;
    triangles.vertexStride = sizeof(Vertex);
    triangles.maxVertex = static_cast<std::uint32_t>(mesh.vertices.size() - 1);
    triangles.indexType = VK_INDEX_TYPE_UINT32;
    triangles.indexData.deviceAddress = index.address;
    VkAccelerationStructureGeometryKHR geometry{
      VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR};
    geometry.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
    geometry.flags = VK_GEOMETRY_OPAQUE_BIT_KHR;
    geometry.geometry.triangles = triangles;
    VkAccelerationStructureBuildGeometryInfoKHR build{
      VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR};
    build.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
    build.flags = mesh.dynamic ? VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR :
                                 VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
    build.geometryCount = 1; build.pGeometries = &geometry;
    const std::uint32_t primitiveCount = static_cast<std::uint32_t>(mesh.indices.size() / 3);
    VkAccelerationStructureBuildSizesInfoKHR sizes{
      VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
    pfnGetAccelerationStructureBuildSizes(device_, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
                                          &build, &primitiveCount, &sizes);
    AccelerationStructure result{};
    result.storage = createBuffer(sizes.accelerationStructureSize,
      VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR |
      VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
      VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT);
    VkAccelerationStructureCreateInfoKHR create{
      VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR};
    create.buffer = result.storage.handle;
    create.size = sizes.accelerationStructureSize;
    create.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
    check(pfnCreateAccelerationStructure(device_, &create, nullptr, &result.handle),
          "vkCreateAccelerationStructureKHR");
    VkAccelerationStructureDeviceAddressInfoKHR address{
      VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR};
    address.accelerationStructure = result.handle;
    result.address = pfnGetAccelerationStructureAddress(device_, &address);
    Buffer scratch = createBuffer(sizes.buildScratchSize,
      VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT);
    build.dstAccelerationStructure = result.handle;
    build.scratchData.deviceAddress = scratch.address;
    VkAccelerationStructureBuildRangeInfoKHR range{primitiveCount, 0, 0, 0};
    const VkAccelerationStructureBuildRangeInfoKHR* ranges[] = {&range};
    VkCommandBuffer command = beginOneShot();
    pfnCmdBuildAccelerationStructures(command, 1, &build, ranges);
    endOneShot(command);
    destroyBuffer(scratch);
    blas_.push_back(result);
  }
  std::vector<VkAccelerationStructureInstanceKHR> instances;
  for (const auto& instance : scene.instances) {
    VkAccelerationStructureInstanceKHR gpu{};
    std::memcpy(gpu.transform.matrix, instance.transform, sizeof(instance.transform));
    gpu.instanceCustomIndex = offsets.at(instance.mesh);
    gpu.mask = instance.mask;
    gpu.instanceShaderBindingTableRecordOffset = 0;
    gpu.flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
    gpu.accelerationStructureReference = blas_.at(instance.mesh).address;
    instances.push_back(gpu);
  }
  instanceBuffer_ = createBuffer(instances.size() * sizeof(instances[0]),
    VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
    VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT);
  uploadBuffer(instances.data(), instanceBuffer_.size, instanceBuffer_);
  VkAccelerationStructureGeometryInstancesDataKHR instanceData{
    VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR};
  instanceData.arrayOfPointers = VK_FALSE;
  instanceData.data.deviceAddress = instanceBuffer_.address;
  VkAccelerationStructureGeometryKHR geometry{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR};
  geometry.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
  geometry.geometry.instances = instanceData;
  VkAccelerationStructureBuildGeometryInfoKHR build{
    VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR};
  build.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
  build.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR |
                VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR;
  build.geometryCount = 1; build.pGeometries = &geometry;
  const std::uint32_t count = static_cast<std::uint32_t>(instances.size());
  VkAccelerationStructureBuildSizesInfoKHR sizes{
    VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
  pfnGetAccelerationStructureBuildSizes(device_, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
                                        &build, &count, &sizes);
  tlasUpdateScratchSize_ = sizes.updateScratchSize;
  tlasInstanceCount_ = count;
  tlas_.storage = createBuffer(sizes.accelerationStructureSize,
    VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT);
  VkAccelerationStructureCreateInfoKHR create{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR};
  create.buffer = tlas_.storage.handle; create.size = sizes.accelerationStructureSize;
  create.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
  check(pfnCreateAccelerationStructure(device_, &create, nullptr, &tlas_.handle),
        "vkCreateAccelerationStructureKHR");
  VkAccelerationStructureDeviceAddressInfoKHR address{
    VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR};
  address.accelerationStructure = tlas_.handle;
  tlas_.address = pfnGetAccelerationStructureAddress(device_, &address);
  Buffer scratch = createBuffer(sizes.buildScratchSize,
    VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT);
  build.dstAccelerationStructure = tlas_.handle;
  build.scratchData.deviceAddress = scratch.address;
  VkAccelerationStructureBuildRangeInfoKHR range{count, 0, 0, 0};
  const VkAccelerationStructureBuildRangeInfoKHR* ranges[] = {&range};
  VkCommandBuffer command = beginOneShot();
  pfnCmdBuildAccelerationStructures(command, 1, &build, ranges);
  endOneShot(command);
  destroyBuffer(scratch);

  VkWriteDescriptorSetAccelerationStructureKHR descriptor{
    VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR};
  descriptor.accelerationStructureCount = 1;
  descriptor.pAccelerationStructures = &tlas_.handle;
  VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
  write.dstSet = rtSet_; write.dstBinding = 0; write.descriptorCount = 1;
  write.descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
  write.pNext = &descriptor;
  vkUpdateDescriptorSets(device_, 1, &write, 0, nullptr);
  hasScene_ = true;
}

void RtRenderer::updateInstanceTransforms(const std::vector<Instance>& instances) {
  if (!hasScene_ || instances.empty() || instances.size() != tlasInstanceCount_) return;
  vkDeviceWaitIdle(device_);
  historyInitialized_=false;
  std::vector<VkAccelerationStructureInstanceKHR> gpuInstances;
  gpuInstances.reserve(instances.size());
  for (const auto& instance : instances) {
    VkAccelerationStructureInstanceKHR gpu{};
    std::memcpy(gpu.transform.matrix, instance.transform, sizeof(instance.transform));
    gpu.instanceCustomIndex = faceOffsets_.at(instance.mesh);
    gpu.mask = instance.mask;
    gpu.flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
    gpu.accelerationStructureReference = blas_.at(instance.mesh).address;
    gpuInstances.push_back(gpu);
  }
  uploadBuffer(gpuInstances.data(), instanceBuffer_.size, instanceBuffer_);
  VkAccelerationStructureGeometryInstancesDataKHR instanceData{
    VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR};
  instanceData.data.deviceAddress = instanceBuffer_.address;
  VkAccelerationStructureGeometryKHR geometry{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR};
  geometry.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
  geometry.geometry.instances = instanceData;
  VkAccelerationStructureBuildGeometryInfoKHR build{
    VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR};
  build.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
  build.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR |
                VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR;
  build.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR;
  build.srcAccelerationStructure = tlas_.handle;
  build.dstAccelerationStructure = tlas_.handle;
  build.geometryCount = 1;
  build.pGeometries = &geometry;
  Buffer scratch = createBuffer(tlasUpdateScratchSize_,
    VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT);
  build.scratchData.deviceAddress = scratch.address;
  VkAccelerationStructureBuildRangeInfoKHR range{
    static_cast<std::uint32_t>(instances.size()), 0, 0, 0};
  const VkAccelerationStructureBuildRangeInfoKHR* ranges[] = {&range};
  VkCommandBuffer command = beginOneShot();
  pfnCmdBuildAccelerationStructures(command, 1, &build, ranges);
  endOneShot(command);
  destroyBuffer(scratch);
}

void RtRenderer::barrierImage(VkCommandBuffer command, VkImage image,
                              VkImageLayout oldLayout, VkImageLayout newLayout,
                              VkPipelineStageFlags2 srcStage, VkPipelineStageFlags2 dstStage,
                              VkAccessFlags2 srcAccess, VkAccessFlags2 dstAccess) {
  VkImageMemoryBarrier2 barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
  barrier.srcStageMask = srcStage; barrier.dstStageMask = dstStage;
  barrier.srcAccessMask = srcAccess; barrier.dstAccessMask = dstAccess;
  barrier.oldLayout = oldLayout; barrier.newLayout = newLayout;
  barrier.image = image;
  barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  VkDependencyInfo dependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
  dependency.imageMemoryBarrierCount = 1; dependency.pImageMemoryBarriers = &barrier;
  auto fn = reinterpret_cast<PFN_vkCmdPipelineBarrier2>(
      vkGetDeviceProcAddr(device_, "vkCmdPipelineBarrier2"));
  fn(command, &dependency);
}

void RtRenderer::submitTrace(VkCommandBuffer command, std::uint32_t imageIndex,
                             float timeSeconds) {
  if(upscaler_) {
    for (auto image:{outputImage_,depth_.image,motion_.image})
      barrierImage(command,image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,
        VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR,
        VK_ACCESS_2_MEMORY_READ_BIT,VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    if(config_.fsr) for(auto img:{dilatedDepth_.image,dilatedMotion_.image,previousDepth_.image})
      barrierImage(command,img,sampleIndex_?VK_IMAGE_LAYOUT_GENERAL:VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,
        VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        VK_ACCESS_2_MEMORY_WRITE_BIT,VK_ACCESS_2_MEMORY_READ_BIT|VK_ACCESS_2_MEMORY_WRITE_BIT);
    barrierImage(command,resolved_.image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,
      VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
      VK_ACCESS_2_TRANSFER_READ_BIT,VK_ACCESS_2_SHADER_WRITE_BIT);
  } else barrierImage(command, outputImage_,
               outputInitialized_ ? VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
                                  : VK_IMAGE_LAYOUT_UNDEFINED,
               VK_IMAGE_LAYOUT_GENERAL,
               outputInitialized_ ? VK_PIPELINE_STAGE_2_TRANSFER_BIT
                                  : VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT,
               VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR,
               outputInitialized_ ? VK_ACCESS_2_TRANSFER_READ_BIT : 0,
               VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
  if (!historyInitialized_) {
    barrierImage(command, historyImage_, VK_IMAGE_LAYOUT_UNDEFINED,
                 VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                 VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                 0, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    VkClearColorValue clear{};
    VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdClearColorImage(command, historyImage_, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                         &clear, 1, &range);
    barrierImage(command, historyImage_, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                 VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                 VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                 VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    historyInitialized_ = true;
  } else if (config_.enableTemporalDenoiser) {
    barrierImage(command,historyImage_,VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_GENERAL,
      VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
      VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,VK_ACCESS_2_SHADER_STORAGE_READ_BIT|VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
  }
  vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_RAY_TRACING_KHR, rtPipeline_);
  vkCmdBindDescriptorSets(command, VK_PIPELINE_BIND_POINT_RAY_TRACING_KHR, rtPipelineLayout_,
                          0, 1, &rtSet_, 0, nullptr);
  auto halton=[](unsigned n,unsigned base) {
    float v=0, factor=1;
    for(;n;n/=base) { factor/=base; v+=(n%base)*factor; }
    return v-.5f;
  };
  const bool jitter=upscaler_ || config_.enableTemporalDenoiser;
  float x=jitter?halton(sampleIndex_%32+1,2):0, y=jitter?halton(sampleIndex_%32+1,3):0;
  std::array<float, 9> push = {timeSeconds, static_cast<float>(config_.raysPerPixel),
    config_.focal, config_.shadows ? 1.f : 0.f,config_.bounces,config_.distance,x,y,upscaler_?1.f:0.f};
  vkCmdPushConstants(command, rtPipelineLayout_, VK_SHADER_STAGE_RAYGEN_BIT_KHR, 0,
                     sizeof(push), push.data());
  pfnCmdTraceRays(command, &raygenRegion_, &missRegion_, &hitRegion_, &callableRegion_,
                  internal_.width, internal_.height, 1);
  if(upscaler_) {
    for (auto image:{outputImage_,depth_.image,motion_.image})
      barrierImage(command,image,VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
        VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,VK_ACCESS_2_SHADER_READ_BIT);
    evaluateUpscaler(command,x,y);
    barrierImage(command,resolved_.image,VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
      VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_2_TRANSFER_BIT,
      VK_ACCESS_2_SHADER_WRITE_BIT,VK_ACCESS_2_TRANSFER_READ_BIT);
  } else if (config_.enableTemporalDenoiser) {
    barrierImage(command, outputImage_, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL,
                 VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR,
                 VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                 VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                 VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_COMPUTE, denoisePipeline_);
    vkCmdBindDescriptorSets(command, VK_PIPELINE_BIND_POINT_COMPUTE,
                            denoisePipelineLayout_, 0, 1, &rtSet_, 0, nullptr);
    vkCmdDispatch(command, (internal_.width + 7) / 8, (internal_.height + 7) / 8, 1);
    barrierImage(command, outputImage_, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                 VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                 VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
  } else {
    barrierImage(command, outputImage_, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                 VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR, VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                 VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
  }
  barrierImage(command, swapchainImages_[imageIndex],
               swapchainInitialized_[imageIndex] ? VK_IMAGE_LAYOUT_PRESENT_SRC_KHR
                                                  : VK_IMAGE_LAYOUT_UNDEFINED,
               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT,
               VK_PIPELINE_STAGE_2_TRANSFER_BIT, 0, VK_ACCESS_2_TRANSFER_WRITE_BIT);
  // The RT target is HDR (R16G16B16A16_SFLOAT), while the swapchain is usually
  // BGRA8_SRGB. A raw vkCmdCopyImage between those formats is invalid and
  // produces the striped/corrupted image seen on the first prototype. Blit
  // performs the required format conversion and keeps the RT target HDR.
  VkImageBlit blit{};
  blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
  const auto src=upscaler_?extent_:internal_;
  blit.srcOffsets[1] = {static_cast<std::int32_t>(src.width),
                        static_cast<std::int32_t>(src.height), 1};
  blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
  blit.dstOffsets[1] = {static_cast<std::int32_t>(extent_.width),
                        static_cast<std::int32_t>(extent_.height), 1};
  vkCmdBlitImage(command, upscaler_?resolved_.image:outputImage_, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                 swapchainImages_[imageIndex], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                 1, &blit, VK_FILTER_LINEAR);
  barrierImage(command, swapchainImages_[imageIndex], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
               VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_TRANSFER_BIT,
               VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, 0);
  swapchainInitialized_[imageIndex] = true;
  outputInitialized_ = true;
  ++sampleIndex_;
}

void RtRenderer::drawFrame(float timeSeconds) {
  if (!hasScene_) return;
  Frame& frame = frames_[frameIndex_];
  check(vkWaitForFences(device_, 1, &frame.fence, VK_TRUE, UINT64_MAX), "vkWaitForFences");
  std::uint32_t imageIndex = 0;
  VkResult acquire = vkAcquireNextImageKHR(device_, swapchain_, UINT64_MAX,
                                           frame.imageAvailable, VK_NULL_HANDLE, &imageIndex);
  if (acquire == VK_ERROR_OUT_OF_DATE_KHR) { resize(config_.width,config_.height); return; }
  if (acquire != VK_SUBOPTIMAL_KHR) check(acquire, "vkAcquireNextImageKHR");
  check(vkResetFences(device_, 1, &frame.fence), "vkResetFences");
  check(vkResetCommandBuffer(frame.commandBuffer, 0), "vkResetCommandBuffer");
  VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  check(vkBeginCommandBuffer(frame.commandBuffer, &begin), "vkBeginCommandBuffer");
  submitTrace(frame.commandBuffer, imageIndex, timeSeconds);
  check(vkEndCommandBuffer(frame.commandBuffer), "vkEndCommandBuffer");
  VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
  VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
  submit.waitSemaphoreCount = 1; submit.pWaitSemaphores = &frame.imageAvailable;
  submit.pWaitDstStageMask = &waitStage;
  submit.commandBufferCount = 1; submit.pCommandBuffers = &frame.commandBuffer;
  submit.signalSemaphoreCount = 1; submit.pSignalSemaphores = &frame.renderFinished;
  check(vkQueueSubmit(graphicsQueue_, 1, &submit, frame.fence), "vkQueueSubmit");
  VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
  present.waitSemaphoreCount = 1; present.pWaitSemaphores = &frame.renderFinished;
  present.swapchainCount = 1; present.pSwapchains = &swapchain_; present.pImageIndices = &imageIndex;
  auto result=vkQueuePresentKHR(presentQueue_, &present);
  if (result==VK_ERROR_OUT_OF_DATE_KHR || result==VK_SUBOPTIMAL_KHR) resize(config_.width,config_.height);
  else check(result,"vkQueuePresentKHR");
  frameIndex_ = (frameIndex_ + 1) % static_cast<std::uint32_t>(frames_.size());
}

void RtRenderer::resize(std::uint32_t width, std::uint32_t height) {
  if (!width || !height) return;
  vkDeviceWaitIdle(device_);
  config_.width = width; config_.height = height;
  destroySwapchainResources();
  createSwapchain();
  createOutputImages();
}

void RtRenderer::configureQuality(std::uint32_t raysPerPixel, bool temporalDenoiser) {
  config_.raysPerPixel = std::clamp(raysPerPixel, 1u, 8u);
  config_.enableTemporalDenoiser = temporalDenoiser;
}

void RtRenderer::destroySceneResources() {
  if (tlas_.handle) pfnDestroyAccelerationStructure(device_, tlas_.handle, nullptr);
  destroyBuffer(tlas_.storage);
  for (auto& as : blas_) {
    if (as.handle) pfnDestroyAccelerationStructure(device_, as.handle, nullptr);
    destroyBuffer(as.storage);
  }
  blas_.clear();
  destroyBuffer(instanceBuffer_);
  for (auto& buffer : meshBuffers_) destroyBuffer(buffer);
  meshBuffers_.clear();
  hasScene_ = false;
}

void RtRenderer::destroySwapchainResources() {
#ifdef GLADOS_FSR3
  if(config_.fsr && upscaler_) {
    ffxFsr3UpscalerContextDestroy(&upscaler_->context);
    delete upscaler_;
    upscaler_=nullptr;
  }
#endif
#ifdef GLADOS_DLSS
  if(upscaler_ && upscaler_->feature) {
    NVSDK_NGX_VULKAN_ReleaseFeature(upscaler_->feature);
    upscaler_->feature=nullptr;
  }
#endif
  for(auto t:{&depth_,&motion_,&resolved_,&dilatedDepth_,&dilatedMotion_,&previousDepth_}) {
    if(t->view) vkDestroyImageView(device_,t->view,nullptr);
    if(t->image) vkDestroyImage(device_,t->image,nullptr);
    if(t->memory) vkFreeMemory(device_,t->memory,nullptr);
    *t={};
  }
  if (outputView_) vkDestroyImageView(device_, outputView_, nullptr);
  if (outputImage_) vkDestroyImage(device_, outputImage_, nullptr);
  if (outputMemory_) vkFreeMemory(device_, outputMemory_, nullptr);
  if (historyView_) vkDestroyImageView(device_, historyView_, nullptr);
  if (historyImage_) vkDestroyImage(device_, historyImage_, nullptr);
  if (historyMemory_) vkFreeMemory(device_, historyMemory_, nullptr);
  outputView_ = historyView_ = VK_NULL_HANDLE;
  outputImage_ = historyImage_ = VK_NULL_HANDLE;
  outputMemory_ = historyMemory_ = VK_NULL_HANDLE;
  for (auto view : swapchainViews_) vkDestroyImageView(device_, view, nullptr);
  swapchainViews_.clear();
  if (swapchain_) vkDestroySwapchainKHR(device_, swapchain_, nullptr);
  swapchain_ = VK_NULL_HANDLE;
  swapchainImages_.clear();
  swapchainInitialized_.clear();
}

} // namespace glados::vkrt
