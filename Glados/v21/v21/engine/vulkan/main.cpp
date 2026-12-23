// Glados RTX: visor nativo con ray tracing por hardware (Vulkan + VK_KHR_ray_query)
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using json = nlohmann::json;
#define VK(x) do { VkResult r_ = (x); if (r_ != VK_SUCCESS && r_ != VK_SUBOPTIMAL_KHR) throw std::runtime_error("Vulkan " + std::to_string(r_) + " en " #x); } while (0)

VkInstance inst; VkPhysicalDevice gpu; VkDevice dev; VkQueue cola; uint32_t familia;
#define FN(n) reinterpret_cast<PFN_##n>(vkGetDeviceProcAddr(dev, #n))

struct Buf { VkBuffer b{}; VkDeviceMemory m{}; void* p{}; VkDeviceAddress a{}; };
uint32_t memoria(uint32_t bits, VkMemoryPropertyFlags f) {
  VkPhysicalDeviceMemoryProperties mp; vkGetPhysicalDeviceMemoryProperties(gpu, &mp);
  for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
    if ((bits >> i & 1) && (mp.memoryTypes[i].propertyFlags & f) == f) return i;
  throw std::runtime_error("sin memoria compatible");
}
Buf buffer(VkDeviceSize n, VkBufferUsageFlags uso, const void* datos = nullptr) {
  Buf r;
  VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
  bi.size = n; bi.usage = uso | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
  VK(vkCreateBuffer(dev, &bi, nullptr, &r.b));
  VkMemoryRequirements req; vkGetBufferMemoryRequirements(dev, r.b, &req);
  VkMemoryAllocateFlagsInfo fl{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, nullptr, VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
  VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, &fl, req.size,
    memoria(req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)};
  VK(vkAllocateMemory(dev, &ai, nullptr, &r.m));
  VK(vkBindBufferMemory(dev, r.b, r.m, 0));
  VK(vkMapMemory(dev, r.m, 0, VK_WHOLE_SIZE, 0, &r.p));
  if (datos) memcpy(r.p, datos, n);
  VkBufferDeviceAddressInfo di{VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, nullptr, r.b};
  r.a = vkGetBufferDeviceAddress(dev, &di);
  return r;
}

VkCommandPool pool; VkCommandBuffer cmd;
void empezar() { VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; VK(vkBeginCommandBuffer(cmd, &b)); }
void enviarYEsperar() {
  VK(vkEndCommandBuffer(cmd));
  VkSubmitInfo s{VK_STRUCTURE_TYPE_SUBMIT_INFO}; s.commandBufferCount = 1; s.pCommandBuffers = &cmd;
  VK(vkQueueSubmit(cola, 1, &s, VK_NULL_HANDLE)); VK(vkQueueWaitIdle(cola));
}
void barrera() {
  VkMemoryBarrier m{VK_STRUCTURE_TYPE_MEMORY_BARRIER, nullptr, VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT};
  vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1, &m, 0, nullptr, 0, nullptr);
}
void transicion(VkImage img, VkImageLayout de, VkImageLayout a) {
  VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
  b.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT; b.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
  b.oldLayout = de; b.newLayout = a; b.image = img; b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
}

// ---------- Estructuras de aceleración ----------
struct Acel { VkAccelerationStructureKHR h{}; Buf mem, scratch; VkAccelerationStructureGeometryKHR geo{}; uint32_t n{}; VkAccelerationStructureTypeKHR tipo{}; };
VkAccelerationStructureBuildGeometryInfoKHR info(Acel& a) {
  VkAccelerationStructureBuildGeometryInfoKHR i{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR};
  i.type = a.tipo; i.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
  i.geometryCount = 1; i.pGeometries = &a.geo; i.dstAccelerationStructure = a.h; i.scratchData.deviceAddress = a.scratch.a;
  return i;
}
void reservar(Acel& a) {
  auto i = info(a);
  VkAccelerationStructureBuildSizesInfoKHR s{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
  FN(vkGetAccelerationStructureBuildSizesKHR)(dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &i, &a.n, &s);
  a.mem = buffer(s.accelerationStructureSize, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR);
  VkAccelerationStructureCreateInfoKHR c{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR};
  c.buffer = a.mem.b; c.size = s.accelerationStructureSize; c.type = a.tipo;
  VK(FN(vkCreateAccelerationStructureKHR)(dev, &c, nullptr, &a.h));
  a.scratch = buffer(s.buildScratchSize + 256, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
  a.scratch.a = (a.scratch.a + 255) & ~VkDeviceAddress(255);
}
void construir(Acel& a) {
  auto i = info(a);
  VkAccelerationStructureBuildRangeInfoKHR r{a.n, 0, 0, 0}; const auto* pr = &r;
  FN(vkCmdBuildAccelerationStructuresKHR)(cmd, 1, &i, &pr);
}

// ---------- Geometría ----------
struct V3 { float x, y, z; };
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
V3 cruz(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V3 unit(V3 a) { float l = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); return l > 0 ? a * (1 / l) : a; }
using Malla = std::vector<V3>; // tres vértices por triángulo
void quad(Malla& m, V3 a, V3 b, V3 c, V3 d) { m.insert(m.end(), {a, b, c, a, c, d}); }
Malla caja() {
  Malla m; V3 v[8];
  for (int i = 0; i < 8; i++) v[i] = {(i & 1) ? .5f : -.5f, (i & 2) ? .5f : -.5f, (i & 4) ? .5f : -.5f};
  int f[6][4] = {{0,2,3,1},{4,5,7,6},{0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3}};
  for (auto& q : f) quad(m, v[q[0]], v[q[1]], v[q[2]], v[q[3]]);
  return m;
}
Malla esfera() {
  Malla m; const float PI = 3.14159265f;
  auto p = [&](int i, int j) { float a = PI * j / 16, b = 2 * PI * i / 32; return V3{.5f * sinf(a) * cosf(b), .5f * cosf(a), .5f * sinf(a) * sinf(b)}; };
  for (int j = 0; j < 16; j++) for (int i = 0; i < 32; i++) quad(m, p(i, j), p(i + 1, j), p(i + 1, j + 1), p(i, j + 1));
  return m;
}
Malla revolucion(float rArriba) { // cilindro (0.5) o cono (0)
  Malla m; const float PI = 3.14159265f;
  for (int i = 0; i < 32; i++) {
    float a = 2 * PI * i / 32, b = 2 * PI * (i + 1) / 32;
    V3 p{.5f * cosf(a), -.5f, .5f * sinf(a)}, q{.5f * cosf(b), -.5f, .5f * sinf(b)};
    V3 s{rArriba * cosf(a), .5f, rArriba * sinf(a)}, t{rArriba * cosf(b), .5f, rArriba * sinf(b)};
    quad(m, p, q, t, s);
    m.insert(m.end(), {V3{0, -.5f, 0}, p, q, V3{0, .5f, 0}, t, s});
  }
  return m;
}

// ---------- Escena de Glados ----------
struct Mat { float color[4], emis[4]; uint32_t info[4]; };
struct Objeto { V3 pos, tam, rot; int malla; bool solido; };
std::vector<Objeto> objetos; std::vector<Mat> mats;
V3 inicioJugador{0, .8f, 3};
void rgb(const std::string& h, float* c) {
  unsigned v = h.size() == 7 ? std::stoul(h.substr(1), nullptr, 16) : 0x888888;
  for (int i = 0; i < 3; i++) c[i] = std::pow(((v >> (16 - 8 * i)) & 255) / 255.f, 2.2f);
}
void anadir(const json& o) {
  std::string f = o.value("forma", "caja");
  int malla = (f == "esfera") ? 1 : (f == "cilindro") ? 2 : (f == "cono") ? 3 : 0;
  auto r = o.value("rot", std::vector<float>{0, 0, 0}); r.resize(3);
  V3 tam{o.value("ancho", 1.f), o.value("alto", 1.f), o.value("fondo", 1.f)};
  if (f == "plano") tam.y *= .02f;
  objetos.push_back({{o.value("x", 0.f), o.value("y", .5f), o.value("z", 0.f)}, tam, {r[0], r[1], r[2]}, malla, o.value("solido", true)});
  Mat m{};
  rgb(o.value("color", "#b5793a"), m.color); m.color[3] = o.value("rugosidad", .7f);
  rgb(o.value("emision", "#000000"), m.emis); m.emis[3] = o.value("metalico", 0.f);
  m.info[1] = malla == 1;
  mats.push_back(m);
}
void cargar(const std::string& ruta) {
  if (ruta.empty()) { // escena de demostración
    anadir({{"y", -.5}, {"ancho", 60}, {"fondo", 60}, {"color", "#3a6b45"}, {"rugosidad", .45}});
    anadir({{"x", -2}, {"y", 1}, {"z", -2}, {"forma", "esfera"}, {"ancho", 2}, {"alto", 2}, {"fondo", 2}, {"color", "#dddddd"}, {"metalico", 1}, {"rugosidad", .03}});
    anadir({{"x", 2}, {"y", 1}, {"z", -3}, {"alto", 2}, {"color", "#c0392b"}, {"rugosidad", .2}});
    anadir({{"x", 1}, {"z", 0}, {"forma", "cono"}, {"color", "#2e86de"}});
    return;
  }
  std::ifstream f(ruta);
  if (!f) throw std::runtime_error("no puedo abrir " + ruta);
  const json proyecto = json::parse(f);
  for (auto& o : proyecto.at("objetos")) {
    std::string tipo = o.value("tipo", "");
    if (tipo == "jugador") inicioJugador = {o.value("x", 0.f), o.value("y", 1.f) - .2f, o.value("z", 0.f)};
    else if (tipo != "camara" && o.value("activo", true) && o.value("visible", true) && !o.value("oculto", false) &&
             o.value("forma", "caja") != "vacio" && o.value("modelo", "").empty()) anadir(o);
  }
}
VkTransformMatrixKHR matriz(const Objeto& o) { // T * Rx * Ry * Rz * S, como three.js
  float a = cosf(o.rot.x), b = sinf(o.rot.x), c = cosf(o.rot.y), d = sinf(o.rot.y), e = cosf(o.rot.z), f = sinf(o.rot.z);
  return {{{c * e * o.tam.x, -c * f * o.tam.y, d * o.tam.z, o.pos.x},
           {(a * f + b * e * d) * o.tam.x, (a * e - b * f * d) * o.tam.y, -b * c * o.tam.z, o.pos.y},
           {(b * f - a * e * d) * o.tam.x, (b * e + a * f * d) * o.tam.y, a * c * o.tam.z, o.pos.z}}};
}
bool choca(V3 p) { // p = centro del jugador; cajas alineadas a los ejes
  for (size_t i = 0; i + 1 < objetos.size(); i++) { auto& o = objetos[i];
    if (o.solido && fabsf(p.x - o.pos.x) < o.tam.x / 2 + .3f && fabsf(p.y - o.pos.y) < o.tam.y / 2 + .79f && fabsf(p.z - o.pos.z) < o.tam.z / 2 + .3f) return true;
  }
  return false;
}

int main(int argc, char** argv) try {
  std::string escena, captura;
  for (int i = 1; i < argc; i++) {
    if (std::string(argv[i]) == "--captura" && i + 1 < argc) captura = argv[++i]; else escena = argv[i];
  }
  GLFWwindow* win = nullptr;
  std::vector<const char*> extI, extD{"VK_KHR_acceleration_structure", "VK_KHR_ray_query", "VK_KHR_deferred_host_operations"};
  if (captura.empty()) {
    if (!glfwInit()) throw std::runtime_error("GLFW no arranca");
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API); glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    win = glfwCreateWindow(1280, 720, "Glados RTX", nullptr, nullptr);
    uint32_t n; auto e = glfwGetRequiredInstanceExtensions(&n); extI.assign(e, e + n);
    extD.push_back("VK_KHR_swapchain");
  }
  VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO}; app.apiVersion = VK_API_VERSION_1_2;
  VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
  ici.pApplicationInfo = &app; ici.enabledExtensionCount = extI.size(); ici.ppEnabledExtensionNames = extI.data();
  VK(vkCreateInstance(&ici, nullptr, &inst));
  VkSurfaceKHR sup{}; if (win) VK(glfwCreateWindowSurface(inst, win, nullptr, &sup));

  // Elegir la primera GPU con ray query, prefiriendo la dedicada
  uint32_t n = 0; vkEnumeratePhysicalDevices(inst, &n, nullptr);
  std::vector<VkPhysicalDevice> gpus(n); vkEnumeratePhysicalDevices(inst, &n, gpus.data());
  for (auto g : gpus) {
    uint32_t k; vkEnumerateDeviceExtensionProperties(g, nullptr, &k, nullptr);
    std::vector<VkExtensionProperties> e(k); vkEnumerateDeviceExtensionProperties(g, nullptr, &k, e.data());
    if (std::none_of(e.begin(), e.end(), [](auto& x) { return !strcmp(x.extensionName, "VK_KHR_ray_query"); })) continue;
    uint32_t q; vkGetPhysicalDeviceQueueFamilyProperties(g, &q, nullptr);
    std::vector<VkQueueFamilyProperties> qs(q); vkGetPhysicalDeviceQueueFamilyProperties(g, &q, qs.data());
    for (uint32_t i = 0; i < q; i++) {
      VkBool32 presenta = !win; if (win) vkGetPhysicalDeviceSurfaceSupportKHR(g, i, sup, &presenta);
      VkPhysicalDeviceProperties p; vkGetPhysicalDeviceProperties(g, &p);
      if ((qs[i].queueFlags & VK_QUEUE_COMPUTE_BIT) && (qs[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && presenta &&
          (!gpu || p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)) { gpu = g; familia = i; break; }
    }
  }
  if (!gpu) throw std::runtime_error("ninguna GPU con ray tracing (VK_KHR_ray_query)");
  VkPhysicalDeviceProperties prop; vkGetPhysicalDeviceProperties(gpu, &prop); std::cout << "GPU: " << prop.deviceName << "\n";
  VkPhysicalDeviceRayQueryFeaturesKHR frq{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR, nullptr, VK_TRUE};
  VkPhysicalDeviceAccelerationStructureFeaturesKHR fas{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR, &frq, VK_TRUE};
  VkPhysicalDeviceVulkan12Features f12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &fas}; f12.bufferDeviceAddress = VK_TRUE;
  float pr = 1;
  VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, familia, 1, &pr};
  VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f12};
  dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &qci; dci.enabledExtensionCount = extD.size(); dci.ppEnabledExtensionNames = extD.data();
  VK(vkCreateDevice(gpu, &dci, nullptr, &dev)); vkGetDeviceQueue(dev, familia, 0, &cola);
  VkCommandPoolCreateInfo pci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, familia};
  VK(vkCreateCommandPool(dev, &pci, nullptr, &pool));
  VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
  VK(vkAllocateCommandBuffers(dev, &cai, &cmd));

  VkExtent2D ext{1280, 720};
  VkSwapchainKHR swap{}; std::vector<VkImage> imagenes;
  if (win) {
    VkSurfaceCapabilitiesKHR cap; VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, sup, &cap));
    if (cap.currentExtent.width != UINT32_MAX) ext = cap.currentExtent;
    uint32_t k; vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, sup, &k, nullptr);
    std::vector<VkSurfaceFormatKHR> fm(k); vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, sup, &k, fm.data());
    auto elegido = fm[0]; for (auto& x : fm) if (x.format == VK_FORMAT_B8G8R8A8_UNORM) elegido = x;
    VkSwapchainCreateInfoKHR s{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    s.surface = sup; s.minImageCount = cap.minImageCount + 1;
    if (cap.maxImageCount) s.minImageCount = std::min(s.minImageCount, cap.maxImageCount);
    s.imageFormat = elegido.format; s.imageColorSpace = elegido.colorSpace; s.imageExtent = ext; s.imageArrayLayers = 1;
    s.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT; s.preTransform = cap.currentTransform;
    s.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR; s.presentMode = VK_PRESENT_MODE_FIFO_KHR; s.clipped = VK_TRUE;
    VK(vkCreateSwapchainKHR(dev, &s, nullptr, &swap));
    vkGetSwapchainImagesKHR(dev, swap, &k, nullptr); imagenes.resize(k); vkGetSwapchainImagesKHR(dev, swap, &k, imagenes.data());
  }

  cargar(escena);
  anadir({{"y", .8}, {"forma", "esfera"}, {"ancho", .6}, {"alto", 1.6}, {"fondo", .6}, {"color", "#f39c12"}, {"rugosidad", .35}}); // jugador

  // BLAS: una por forma básica
  std::vector<Malla> mallas{caja(), esfera(), revolucion(.5f), revolucion(0)};
  std::vector<float> normales; std::vector<uint32_t> inicio; std::vector<Acel> blas(mallas.size());
  const VkBufferUsageFlags entrada = VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR;
  for (size_t i = 0; i < mallas.size(); i++) {
    auto& m = mallas[i]; inicio.push_back(normales.size() / 4);
    for (size_t t = 0; t < m.size(); t += 3) { V3 q = unit(cruz(m[t + 1] - m[t], m[t + 2] - m[t])); normales.insert(normales.end(), {q.x, q.y, q.z, 0}); }
    Buf vb = buffer(m.size() * sizeof(V3), entrada, m.data());
    auto& a = blas[i]; a.tipo = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR; a.n = m.size() / 3;
    a.geo = {VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR}; a.geo.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR; a.geo.flags = VK_GEOMETRY_OPAQUE_BIT_KHR;
    auto& t = a.geo.geometry.triangles;
    t = {VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR};
    t.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT; t.vertexData.deviceAddress = vb.a; t.vertexStride = sizeof(V3);
    t.maxVertex = m.size() - 1; t.indexType = VK_INDEX_TYPE_NONE_KHR;
    reservar(a); empezar(); construir(a); enviarYEsperar();
  }
  // TLAS: una instancia por objeto, se reconstruye cada fotograma
  std::vector<VkAccelerationStructureInstanceKHR> ins(objetos.size());
  for (size_t i = 0; i < objetos.size(); i++) {
    mats[i].info[0] = inicio[objetos[i].malla];
    VkAccelerationStructureDeviceAddressInfoKHR d{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR, nullptr, blas[objetos[i].malla].h};
    ins[i] = {matriz(objetos[i]), uint32_t(i), 0xFF, 0, VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR, FN(vkGetAccelerationStructureDeviceAddressKHR)(dev, &d)};
  }
  Buf bIns = buffer(ins.size() * sizeof(ins[0]), entrada, ins.data());
  Acel tlas; tlas.tipo = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR; tlas.n = ins.size();
  tlas.geo = {VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR}; tlas.geo.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
  tlas.geo.geometry.instances = {VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR};
  tlas.geo.geometry.instances.data.deviceAddress = bIns.a;
  reservar(tlas);
  Buf bMat = buffer(mats.size() * sizeof(Mat), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, mats.data());
  Buf bNor = buffer(normales.size() * 4, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, normales.data());

  // Imagen de salida
  VkImage img; VkImageView vista; VkDeviceMemory mImg;
  VkImageCreateInfo im{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
  im.imageType = VK_IMAGE_TYPE_2D; im.format = VK_FORMAT_R8G8B8A8_UNORM; im.extent = {ext.width, ext.height, 1};
  im.mipLevels = im.arrayLayers = 1; im.samples = VK_SAMPLE_COUNT_1_BIT; im.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
  VK(vkCreateImage(dev, &im, nullptr, &img));
  VkMemoryRequirements rq; vkGetImageMemoryRequirements(dev, img, &rq);
  VkMemoryAllocateInfo ma{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, rq.size, memoria(rq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)};
  VK(vkAllocateMemory(dev, &ma, nullptr, &mImg)); VK(vkBindImageMemory(dev, img, mImg, 0));
  VkImageViewCreateInfo iv{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
  iv.image = img; iv.viewType = VK_IMAGE_VIEW_TYPE_2D; iv.format = im.format; iv.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  VK(vkCreateImageView(dev, &iv, nullptr, &vista));
  empezar(); transicion(img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL); enviarYEsperar();

  // Pipeline
  VkDescriptorType tipos[4] = {VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER};
  VkDescriptorSetLayoutBinding bd[4]; VkDescriptorPoolSize ps[4];
  for (uint32_t i = 0; i < 4; i++) { bd[i] = {i, tipos[i], 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr}; ps[i] = {tipos[i], 1}; }
  VkDescriptorSetLayoutCreateInfo li{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, 4, bd};
  VkDescriptorSetLayout sl; VK(vkCreateDescriptorSetLayout(dev, &li, nullptr, &sl));
  VkPushConstantRange pc{VK_SHADER_STAGE_COMPUTE_BIT, 0, 64};
  VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &sl, 1, &pc};
  VkPipelineLayout layout; VK(vkCreatePipelineLayout(dev, &pl, nullptr, &layout));
  std::string dir = argv[0]; dir = dir.substr(0, dir.find_last_of('/') + 1);
  std::ifstream sf(dir + "rt.spv", std::ios::binary);
  std::vector<char> spv((std::istreambuf_iterator<char>(sf)), {});
  if (spv.empty()) throw std::runtime_error("falta rt.spv junto al ejecutable");
  VkShaderModuleCreateInfo sm{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, spv.size(), reinterpret_cast<uint32_t*>(spv.data())};
  VkShaderModule mod; VK(vkCreateShaderModule(dev, &sm, nullptr, &mod));
  VkComputePipelineCreateInfo cp{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
  cp.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_COMPUTE_BIT, mod, "main", nullptr}; cp.layout = layout;
  VkPipeline pipe; VK(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cp, nullptr, &pipe));
  VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, 1, 4, ps};
  VkDescriptorPool dpool; VK(vkCreateDescriptorPool(dev, &dp, nullptr, &dpool));
  VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, dpool, 1, &sl};
  VkDescriptorSet set; VK(vkAllocateDescriptorSets(dev, &da, &set));
  VkWriteDescriptorSetAccelerationStructureKHR wa{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR, nullptr, 1, &tlas.h};
  VkDescriptorImageInfo di{VK_NULL_HANDLE, vista, VK_IMAGE_LAYOUT_GENERAL};
  VkDescriptorBufferInfo dm{bMat.b, 0, VK_WHOLE_SIZE}, dn{bNor.b, 0, VK_WHOLE_SIZE};
  VkWriteDescriptorSet w[4];
  for (uint32_t i = 0; i < 4; i++) w[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, i, 0, 1, tipos[i], nullptr, nullptr, nullptr};
  w[0].pNext = &wa; w[1].pImageInfo = &di; w[2].pBufferInfo = &dm; w[3].pBufferInfo = &dn;
  vkUpdateDescriptorSets(dev, 4, w, 0, nullptr);

  VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
  VkSemaphore libre; VK(vkCreateSemaphore(dev, &si, nullptr, &libre));
  std::vector<VkSemaphore> hecho(imagenes.size()); for (auto& s : hecho) VK(vkCreateSemaphore(dev, &si, nullptr, &s));
  Buf salida = buffer(VkDeviceSize(ext.width) * ext.height * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT);

  float giro = 0, incl = .35f, velY = 0; V3 yo = inicioJugador;
  double antes = win ? glfwGetTime() : 0, mx = 0, my = 0;
  while (!win || !glfwWindowShouldClose(win)) {
    if (win) {
      glfwPollEvents();
      auto k = [&](int t) { return glfwGetKey(win, t) == GLFW_PRESS; };
      if (k(GLFW_KEY_ESCAPE)) break;
      double ahora = glfwGetTime(), x, y; float dt = std::min(float(ahora - antes), .05f); antes = ahora;
      glfwGetCursorPos(win, &x, &y);
      if (glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS) { giro += float(x - mx) * .005f; incl = std::clamp(incl + float(y - my) * .005f, .05f, 1.2f); }
      mx = x; my = y;
      V3 ad{sinf(giro), 0, -cosf(giro)}, la{cosf(giro), 0, sinf(giro)};
      V3 mov = unit(ad * float(k(GLFW_KEY_W) - k(GLFW_KEY_S)) + la * float(k(GLFW_KEY_D) - k(GLFW_KEY_A))) * (5 * dt);
      V3 px = yo; px.x += mov.x; if (!choca(px)) yo = px;
      V3 pz = yo; pz.z += mov.z; if (!choca(pz)) yo = pz;
      velY -= 20 * dt; V3 py = yo; py.y += velY * dt;
      if (py.y <= .8f || choca(py)) { // apoyado en el suelo o en un objeto
        if (py.y <= .8f) yo.y = .8f;
        velY = (velY < 0 && k(GLFW_KEY_SPACE)) ? 7.f : 0.f;
      } else yo = py;
    }
    objetos.back().pos = yo; ins.back().transform = matriz(objetos.back());
    memcpy(bIns.p, ins.data(), ins.size() * sizeof(ins[0]));
    V3 foco = yo + V3{0, .8f, 0};
    V3 ojo = foco + V3{-sinf(giro) * cosf(incl), sinf(incl), cosf(giro) * cosf(incl)} * 6;
    V3 del = unit(foco - ojo), der = unit(cruz(del, {0, 1, 0})), arr = cruz(der, del);
    float th = tanf(.6545f); der = der * (th * ext.width / ext.height); arr = arr * th;
    float push[16] = {ojo.x, ojo.y, ojo.z, 0, del.x, del.y, del.z, 0, der.x, der.y, der.z, 0, arr.x, arr.y, arr.z, 0};

    uint32_t idx = 0;
    if (win) VK(vkAcquireNextImageKHR(dev, swap, UINT64_MAX, libre, VK_NULL_HANDLE, &idx));
    empezar(); construir(tlas); barrera();
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipe);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &set, 0, nullptr);
    vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 64, push);
    vkCmdDispatch(cmd, (ext.width + 7) / 8, (ext.height + 7) / 8, 1); barrera();
    if (!win) {
      VkBufferImageCopy c{}; c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; c.imageExtent = im.extent;
      vkCmdCopyImageToBuffer(cmd, img, VK_IMAGE_LAYOUT_GENERAL, salida.b, 1, &c);
      enviarYEsperar();
      std::ofstream o(captura, std::ios::binary); o << "P6\n" << ext.width << " " << ext.height << "\n255\n";
      for (size_t i = 0; i < size_t(ext.width) * ext.height; i++) o.write(static_cast<char*>(salida.p) + i * 4, 3);
      break;
    }
    transicion(imagenes[idx], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkImageBlit bl{}; bl.srcSubresource = bl.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    bl.srcOffsets[1] = bl.dstOffsets[1] = {int(ext.width), int(ext.height), 1};
    vkCmdBlitImage(cmd, img, VK_IMAGE_LAYOUT_GENERAL, imagenes[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl, VK_FILTER_NEAREST);
    transicion(imagenes[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    VK(vkEndCommandBuffer(cmd));
    VkPipelineStageFlags espera = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    VkSubmitInfo s{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr, 1, &libre, &espera, 1, &cmd, 1, &hecho[idx]};
    VK(vkQueueSubmit(cola, 1, &s, VK_NULL_HANDLE));
    VkPresentInfoKHR p{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, nullptr, 1, &hecho[idx], 1, &swap, &idx};
    VK(vkQueuePresentKHR(cola, &p)); VK(vkQueueWaitIdle(cola));
  }
  vkDeviceWaitIdle(dev);
  return 0; // el sistema libera los recursos al salir
} catch (const std::exception& e) { std::cerr << "Error: " << e.what() << "\n"; return 1; }
