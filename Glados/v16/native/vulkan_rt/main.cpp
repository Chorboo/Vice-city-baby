#include "RtRenderer.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <chrono>
#include <iostream>

int main() {
  if (!glfwInit()) {
    std::cerr << "GLFW initialization failed\n";
    return 1;
  }
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  GLFWwindow* window = glfwCreateWindow(1280, 720, "Glados - Vulkan RT", nullptr, nullptr);
  if (!window) {
    glfwTerminate();
    return 1;
  }

  try {
    glados::vkrt::RendererConfig config;
    config.width = 1280;
    config.height = 720;
    config.raysPerPixel = 1; // RTX 2060 target: add temporal accumulation before raising this.
    glados::vkrt::RtRenderer renderer(window, config);
    if (!renderer.supportsHardwareRayTracing())
      throw std::runtime_error("Hardware ray tracing is not available");

    const auto start = std::chrono::steady_clock::now();
    while (!glfwWindowShouldClose(window)) {
      glfwPollEvents();
      int width = 0, height = 0;
      glfwGetFramebufferSize(window, &width, &height);
      if (width > 0 && height > 0) {
        renderer.drawFrame(std::chrono::duration<float>(
          std::chrono::steady_clock::now() - start).count());
      }
    }
  } catch (const std::exception& error) {
    std::cerr << "Glados Vulkan RT error: " << error.what() << '\n';
    glfwDestroyWindow(window);
    glfwTerminate();
    return 1;
  }
  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}
