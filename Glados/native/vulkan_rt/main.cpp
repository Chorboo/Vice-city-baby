#include "RtRenderer.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <chrono>
#include <algorithm>
#include <array>
#include <cmath>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <iterator>
#include <mutex>
#include <regex>
#include <sstream>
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

bool booleanValue(const std::string& json, const char* key, bool fallback) {
  const std::regex pattern(std::string("\"") + key + R"("\s*:\s*(true|false))");
  std::smatch match;
  if (!std::regex_search(json, match, pattern)) return fallback;
  return match[1].str() == "true";
}

std::array<float, 3> rotation(const std::string& object) {
  const auto start = object.find("\"rot\"");
  if (start == std::string::npos) return {0, 0, 0};
  const auto begin = object.find('[', start);
  const auto end = object.find(']', begin);
  if (begin == std::string::npos || end == std::string::npos) return {0, 0, 0};
  std::array<float, 3> result{};
  std::string values = object.substr(begin + 1, end - begin - 1);
  std::replace(values.begin(), values.end(), ',', ' ');
  std::istringstream stream(values);
  stream >> result[0] >> result[1] >> result[2];
  return result;
}

glados::vkrt::Scene parseScene(const std::string& json) {
  glados::vkrt::Scene scene;
  const auto objectsStart = json.find("\"objetos\"");
  if (objectsStart == std::string::npos) return scene;
  const auto arrayStart = json.find('[', objectsStart);
  std::size_t arrayEnd = std::string::npos;
  int depth = 0;
  bool quoted = false, escaped = false;
  for (std::size_t i = arrayStart; i < json.size(); ++i) {
    const char c = json[i];
    if (quoted) {
      if (escaped) escaped = false;
      else if (c == '\\') escaped = true;
      else if (c == '"') quoted = false;
      continue;
    }
    if (c == '"') { quoted = true; continue; }
    if (c == '[') ++depth;
    else if (c == ']' && --depth == 0) { arrayEnd = i; break; }
  }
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
    const auto rot = rotation(object);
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
    const float cx = std::cos(rot[1]), sx = std::sin(rot[1]);
    const float cy = std::cos(rot[0]), sy = std::sin(rot[0]);
    const float cz = std::cos(rot[2]), sz = std::sin(rot[2]);
    instance.transform[0] = (cz * cx - sz * sy * sx) * 1.0f;
    instance.transform[1] = (-sz * cy) * 1.0f;
    instance.transform[2] = (cz * sx + sz * sy * cx) * 1.0f;
    instance.transform[4] = (sz * cx + cz * sy * sx);
    instance.transform[5] = (cz * cy);
    instance.transform[6] = (sz * sx - cz * sy * cx);
    instance.transform[8] = (-cy * sx);
    instance.transform[9] = sy;
    instance.transform[10] = cy * cx;
    instance.transform[3] = x; instance.transform[7] = y; instance.transform[11] = z;
    instance.mesh = static_cast<std::uint32_t>(scene.meshes.size() - 1);
    instance.customIndex = static_cast<std::uint32_t>(scene.instances.size());
    scene.instances.push_back(instance);
    cursor = end + 1;
  }
  return scene;
}
}

int main(int argc, char** argv) {
  const bool snapshot = argc>1 && std::string(argv[1])=="--mesh";
  const bool test = argc>2 && std::string(argv[2])=="--test";
  if (!glfwInit()) {
    std::cerr << "GLFW initialization failed\n";
    return 1;
  }
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  if (snapshot) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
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
    for (int i=2;i<argc;++i) {
      const std::string arg=argv[i];
      if (arg=="--fsr-quality") config.fsr=1;
      if (arg=="--fsr-balanced") config.fsr=2;
      if (arg=="--fsr-performance") config.fsr=3;
      if (arg=="--dlss-quality") config.dlss=1;
      if (arg=="--dlss-balanced") config.dlss=2;
      if (arg=="--dlss-performance") config.dlss=3;
      if (arg=="--scale-75") config.renderScale=.75f;
      if (arg=="--scale-50") config.renderScale=.5f;
    }
    glados::vkrt::Scene preview;
    if(snapshot) {
      // Float32: caras, muestras, temporal, focal, sombras, rebotes, distancia; XYZ × 3, RGB24 y reflectividad.
      auto read=[](float* data,size_t n) {
        if(!std::cin.read(reinterpret_cast<char*>(data),sizeof(float)*n)) throw std::runtime_error("Malla incompleta");
        for(size_t i=0;i<n;++i) if(!std::isfinite(data[i])) throw std::runtime_error("Valor no finito");
      };
      float header[7]; read(header,7);
      if(header[0]<1 || header[0]>1000000 || std::floor(header[0])!=header[0]) throw std::runtime_error("Limite de caras");
      config.raysPerPixel=std::clamp(header[1],1.f,8.f);
      config.enableTemporalDenoiser=header[2]!=0;
      config.focal=std::clamp(header[3],.05f,50.f);
      config.shadows=header[4]!=0;
      config.bounces=std::clamp(header[5],0.f,4.f);
      config.distance=std::clamp(header[6],1.f,10000.f);
      auto& mesh=preview.meshes.emplace_back();
      const auto count=static_cast<size_t>(header[0]);
      mesh.vertices.resize(count*3); mesh.indices.resize(count*3); mesh.colors.resize(count);
      std::cin.tie(nullptr);
      for(size_t i=0;i<count;++i) {
        float face[11]; read(face,11);
        for(int j=0;j<3;j++){
          auto k=3*i+j;
          std::copy_n(face+3*j,3,mesh.vertices[k].position);
          mesh.indices[k]=k;
        }
        mesh.colors[i]=static_cast<uint32_t>(std::clamp(face[9],0.f,16777215.f)) |
          (static_cast<uint32_t>(std::clamp(face[10],0.f,1.f)*255)<<24);
      }
      preview.instances.emplace_back();
    }
    glados::vkrt::RtRenderer renderer(window, config);
    if (!renderer.supportsHardwareRayTracing())
      throw std::runtime_error("Hardware ray tracing is not available");

    std::string socketPath = "/tmp/glados-vulkan.sock";
    if (argc > 1) socketPath = argv[1];
    if(snapshot) {
      renderer.uploadEditorPreview(preview);
      if(!test) glfwShowWindow(window);
    } else std::thread(socketServer, socketPath).detach();
    unsigned frames=0;
    int lastWidth=0,lastHeight=0;
    unsigned remaining=0;
    const auto start = std::chrono::steady_clock::now();
    std::string lastMessage;
    while (!glfwWindowShouldClose(window)) {
      if(snapshot && !test && frames && !remaining) glfwWaitEvents();
      else glfwPollEvents();
      if(glfwGetKey(window,GLFW_KEY_ESCAPE)==GLFW_PRESS) break;
      {
        std::lock_guard lock(messageMutex);
        if (!pendingMessage.empty() && pendingMessage != lastMessage) {
          lastMessage = pendingMessage;
          auto scene = parseScene(lastMessage);
          const auto samples = static_cast<std::uint32_t>(
            std::max(1.0f, number(lastMessage, "muestras", 1)));
          renderer.configureQuality(samples, booleanValue(lastMessage, "denoiser", true));
          if (!scene.meshes.empty()) renderer.uploadEditorPreview(scene);
        }
      }
      int width = 0, height = 0;
      glfwGetFramebufferSize(window, &width, &height);
      if (width > 0 && height > 0) {
        if(width!=lastWidth || height!=lastHeight) {
          lastWidth=width; lastHeight=height;
          remaining=config.dlss || config.fsr ? 32 : config.enableTemporalDenoiser ? 16 : 2;
        }
        if(remaining) --remaining;
        renderer.drawFrame(std::chrono::duration<float>(
          std::chrono::steady_clock::now() - start).count());
        if(++frames==1) std::cout<<"READY"<<std::endl;
        if(test && frames==5) break;
      } else glfwWaitEventsTimeout(.1);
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
