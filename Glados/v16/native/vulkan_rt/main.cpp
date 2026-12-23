#include "RtRenderer.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <chrono>
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <iterator>
#include <mutex>
#include <regex>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <thread>
#include <unistd.h>

namespace {
std::mutex messageMutex;
std::string pendingMessage;
std::atomic_bool running = true;

void socketServer(const std::string& path) {
  std::remove(path.c_str());
  const int server = socket(AF_UNIX, SOCK_STREAM, 0);
  if (server < 0) return;
  sockaddr_un address{};
  address.sun_family = AF_UNIX;
  std::snprintf(address.sun_path, sizeof(address.sun_path), "%s", path.c_str());
  if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0 ||
      listen(server, 4) < 0) {
    close(server);
    return;
  }
  while (running) {
    const int client = accept(server, nullptr, nullptr);
    if (client < 0) continue;
    std::string message;
    char buffer[8192];
    ssize_t readBytes = 0;
    while ((readBytes = read(client, buffer, sizeof(buffer))) > 0)
      message.append(buffer, static_cast<std::size_t>(readBytes));
    close(client);
    if (!message.empty()) {
      std::lock_guard lock(messageMutex);
      pendingMessage = std::move(message);
    }
  }
  close(server);
  std::remove(path.c_str());
}

float number(const std::string& object, const char* key, float fallback) {
  const std::regex pattern(std::string("\"") + key + R"("\s*:\s*(-?[0-9]+(?:\.[0-9]+)?(?:[eE][+-]?[0-9]+)?))");
  std::smatch match;
  return std::regex_search(object, match, pattern) ? std::stof(match[1].str()) : fallback;
}

glados::vkrt::Scene parseScene(const std::string& json) {
  glados::vkrt::Scene scene;
  const auto objectsStart = json.find("\"objetos\"");
  if (objectsStart == std::string::npos) return scene;
  const auto arrayStart = json.find('[', objectsStart);
  const auto arrayEnd = json.find(']', arrayStart);
  if (arrayStart == std::string::npos || arrayEnd == std::string::npos) return scene;
  const std::string array = json.substr(arrayStart + 1, arrayEnd - arrayStart - 1);
  std::size_t cursor = 0;
  while (cursor < array.size()) {
    const auto begin = array.find('{', cursor);
    if (begin == std::string::npos) break;
    const auto end = array.find('}', begin);
    if (end == std::string::npos) break;
    const std::string object = array.substr(begin, end - begin + 1);
    const float x = number(object, "x", 0), y = number(object, "y", 0.5f);
    const float z = number(object, "z", 0);
    const float w = std::max(0.05f, number(object, "ancho", 1));
    const float h = std::max(0.05f, number(object, "alto", 1));
    const float d = std::max(0.05f, number(object, "fondo", 1));
    glados::vkrt::Mesh mesh;
    const glados::vkrt::Vertex vertices[] = {
      {{-w/2,-h/2,-d/2},{0,0,-1},{0,0}}, {{w/2,-h/2,-d/2},{0,0,-1},{1,0}},
      {{w/2,h/2,-d/2},{0,0,-1},{1,1}}, {{-w/2,h/2,-d/2},{0,0,-1},{0,1}},
      {{-w/2,-h/2,d/2},{0,0,1},{0,0}}, {{w/2,-h/2,d/2},{0,0,1},{1,0}},
      {{w/2,h/2,d/2},{0,0,1},{1,1}}, {{-w/2,h/2,d/2},{0,0,1},{0,1}}
    };
    mesh.vertices.assign(std::begin(vertices), std::end(vertices));
    mesh.indices = {0,1,2, 0,2,3, 5,4,7, 5,7,6, 4,0,3, 4,3,7,
                    1,5,6, 1,6,2, 3,2,6, 3,6,7, 4,5,1, 4,1,0};
    scene.meshes.push_back(std::move(mesh));
    glados::vkrt::Instance instance;
    instance.transform[3] = x;
    instance.transform[7] = y;
    instance.transform[11] = z;
    instance.mesh = static_cast<std::uint32_t>(scene.meshes.size() - 1);
    scene.instances.push_back(instance);
    cursor = end + 1;
  }
  return scene;
}
}

int main(int argc, char** argv) {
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

    std::string socketPath = "/tmp/glados-vulkan.sock";
    if (argc > 1) socketPath = argv[1];
    std::thread server(socketServer, socketPath);
    server.detach();
    const auto start = std::chrono::steady_clock::now();
    std::string lastMessage;
    while (!glfwWindowShouldClose(window)) {
      glfwPollEvents();
      {
        std::lock_guard lock(messageMutex);
        if (!pendingMessage.empty() && pendingMessage != lastMessage) {
          lastMessage = pendingMessage;
          auto scene = parseScene(lastMessage);
          if (!scene.meshes.empty()) renderer.uploadEditorPreview(scene);
        }
      }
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
