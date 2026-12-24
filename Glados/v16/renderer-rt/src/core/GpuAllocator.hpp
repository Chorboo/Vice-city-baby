// Subasignador de memoria GPU con bloques y listas de huecos.
// Se usa en lugar de VMA para que el esqueleto no dependa de librerías externas
// y para tener control explícito del presupuesto de los 6 GB de la RTX 2060.
//
// Estrategia (suficiente y robusta para un motor pequeño/mediano):
//   - Un bloque = una vkAllocateMemory de un tipo de memoria concreto.
//   - Los bloques DEVICE_LOCAL se crean de 64 MiB (o del tamaño pedido si es
//     mayor); los HOST_VISIBLE de 16 MiB. Los recursos grandes que no caben se
//     asignan en un bloque propio.
//   - Las asignaciones se hacen por "first fit" con alineación y se liberan
//     fusionando huecos contiguos; un bloque totalmente libre se destruye.
//   - Las imágenes con requisito de asignación dedicada (dedicated allocation)
//     se soportan con un bloque dedicado.
#pragma once

#include "VkCommon.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace glados::render::vk {

struct Allocation {
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkDeviceSize offset = 0;
    VkDeviceSize size = 0;
};

class GpuAllocator {
public:
    void init(VkDevice device, VkPhysicalDevice physicalDevice, VkInstance instance);
    void shutdown();

    // Devuelve una asignación alineada a req.alignment (mínimo 256 bytes, que
    // cubre la alineación de direcciones de dispositivo de buffers).
    Allocation allocate(const VkMemoryRequirements& req, VkMemoryPropertyFlags props,
                        const VkMemoryDedicatedAllocateInfo* dedicated, const char* tag);
    void free(const Allocation& alloc);

    uint32_t findMemoryType(uint32_t typeBits, VkMemoryPropertyFlags props) const;

    VkDeviceSize committedBytes() const { return m_committedBytes; }
    // Presupuesto total (en bytes) del heap DEVICE_LOCAL si VK_EXT_memory_budget
    // está disponible; 0 si no se conoce.
    VkDeviceSize deviceLocalBudget() const { return m_deviceLocalBudget; }
    bool hasBudgetExtension() const { return m_hasBudget; }

private:
    struct Range { VkDeviceSize offset = 0, size = 0; bool free = true; };
    struct Block {
        VkDeviceMemory memory = VK_NULL_HANDLE;
        uint32_t typeIndex = 0;
        VkDeviceSize size = 0;
        bool dedicated = false;
        std::vector<Range> ranges;
    };

    Block* createBlock(uint32_t typeIndex, VkDeviceSize size, bool dedicated, const char* tag);
    void destroyBlock(Block* block);
    static VkDeviceSize blockHint(VkMemoryPropertyFlags props);

    VkDevice m_device = VK_NULL_HANDLE;
    VkPhysicalDevice m_physical = VK_NULL_HANDLE;
    VkPhysicalDeviceMemoryProperties m_memProps{};
    std::vector<std::unique_ptr<Block>> m_blocks;
    VkDeviceSize m_committedBytes = 0;

    bool m_hasBudget = false;
    VkDeviceSize m_deviceLocalBudget = 0;
    std::string m_debugName;
};

} // namespace glados::render::vk
