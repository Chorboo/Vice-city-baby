#include "GpuAllocator.hpp"

#include <algorithm>
#include <cstdio>

namespace glados::render::vk {

void GpuAllocator::init(VkDevice device, VkPhysicalDevice physicalDevice, VkInstance instance) {
    m_device = device;
    m_physical = physicalDevice;
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &m_memProps);

    // Presupuesto real del heap device-local con VK_EXT_memory_budget (1.1+).
    // En la RTX 2060 el heap 0 suele ser ~6 GiB menos lo reservado por el SO.
    m_hasBudget = false;
    m_deviceLocalBudget = 0;

    uint32_t extCount = 0;
    vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &extCount, nullptr);
    std::vector<VkExtensionProperties> exts(extCount);
    vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &extCount, exts.data());
    bool hasBudgetExt = false;
    for (const auto& e : exts) {
        if (std::string(e.extensionName) == VK_EXT_MEMORY_BUDGET_EXTENSION_NAME) { hasBudgetExt = true; break; }
    }

    if (hasBudgetExt) {
        VkPhysicalDeviceMemoryBudgetPropertiesEXT budget{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
        VkPhysicalDeviceMemoryProperties2 props2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2};
        props2.pNext = &budget;
        vkGetPhysicalDeviceMemoryProperties2(physicalDevice, &props2);
        for (uint32_t i = 0; i < m_memProps.memoryTypeCount; ++i) {
            if ((m_memProps.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) &&
                !(m_memProps.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) {
                uint32_t heap = m_memProps.memoryTypes[i].heapIndex;
                m_deviceLocalBudget = std::max(m_deviceLocalBudget, budget.heapBudget[heap]);
                m_hasBudget = true;
            }
        }
    }
    (void)instance;
}

void GpuAllocator::shutdown() {
    for (auto& b : m_blocks) {
        if (b->memory != VK_NULL_HANDLE) vkFreeMemory(m_device, b->memory, nullptr);
    }
    m_blocks.clear();
    m_committedBytes = 0;
    m_device = VK_NULL_HANDLE;
}

uint32_t GpuAllocator::findMemoryType(uint32_t typeBits, VkMemoryPropertyFlags props) const {
    for (uint32_t i = 0; i < m_memProps.memoryTypeCount; ++i) {
        if ((typeBits & (1u << i)) &&
            (m_memProps.memoryTypes[i].propertyFlags & props) == props) {
            return i;
        }
    }
    throw std::runtime_error("No hay tipo de memoria Vulkan que cumpla las propiedades pedidas");
}

VkDeviceSize GpuAllocator::blockHint(VkMemoryPropertyFlags props) {
    if ((props & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) &&
        !(props & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) {
        return 64ull * 1024 * 1024;
    }
    return 16ull * 1024 * 1024;
}

GpuAllocator::Block* GpuAllocator::createBlock(uint32_t typeIndex, VkDeviceSize size, bool dedicated, const char* tag) {
    auto block = std::make_unique<Block>();
    block->typeIndex = typeIndex;
    block->size = size;
    block->dedicated = dedicated;

    VkMemoryAllocateFlagsInfo flagsInfo{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO};
    flagsInfo.flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
    VkMemoryAllocateInfo info{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    info.pNext = &flagsInfo;
    info.allocationSize = size;
    info.memoryTypeIndex = typeIndex;

    VkResult r = vkAllocateMemory(m_device, &info, nullptr, &block->memory);
    if (r != VK_SUCCESS) {
        // Reintento sin el flag de device address por si el tipo de memoria no
        // lo admite en algún driver; los buffers que lo necesitan fallarán antes.
        info.pNext = nullptr;
        r = vkAllocateMemory(m_device, &info, nullptr, &block->memory);
        if (r != VK_SUCCESS) {
            throw std::runtime_error(std::string("vkAllocateMemory('") + (tag ? tag : "?") + "', " +
                                     std::to_string(size) + " bytes) falló: " + resultName(r));
        }
    }

    block->ranges.push_back(Range{0, size, true});
    m_committedBytes += size;
    Block* raw = block.get();
    m_blocks.push_back(std::move(block));
    return raw;
}

void GpuAllocator::destroyBlock(Block* block) {
    if (!block) return;
    vkFreeMemory(m_device, block->memory, nullptr);
    m_committedBytes -= block->size;
    m_blocks.erase(std::remove_if(m_blocks.begin(), m_blocks.end(),
                                  [block](const std::unique_ptr<Block>& b) { return b.get() == block; }),
                   m_blocks.end());
}

Allocation GpuAllocator::allocate(const VkMemoryRequirements& req, VkMemoryPropertyFlags props,
                                  const VkMemoryDedicatedAllocateInfo* dedicated, const char* tag) {
    const uint32_t typeIndex = findMemoryType(req.memoryTypeBits, props);
    const VkDeviceSize align = std::max<VkDeviceSize>(req.alignment, 256);
    const VkDeviceSize size = std::max<VkDeviceSize>(req.size, 16);

    if (dedicated) {
        // Bloque dedicado del tamaño exacto (redondeado a 64 KiB).
        const VkDeviceSize blockSize = alignUp(size, 65536);
        Block* block = createBlock(typeIndex, blockSize, true, tag);
        block->ranges[0].free = false;
        block->ranges[0].size = size;
        return Allocation{block->memory, 0, size};
    }

    // First fit en bloques existentes del mismo tipo.
    for (auto& bp : m_blocks) {
        Block* block = bp.get();
        if (block->typeIndex != typeIndex || block->dedicated) continue;
        for (size_t i = 0; i < block->ranges.size(); ++i) {
            Range& rg = block->ranges[i];
            if (!rg.free) continue;
            const VkDeviceSize start = alignUp(rg.offset, align);
            if (start > rg.offset && rg.size < (start - rg.offset)) continue;
            const VkDeviceSize end = start + size;
            if (end > rg.offset + rg.size) continue;

            const VkDeviceSize oldEnd = rg.offset + rg.size;
            if (start > rg.offset) {
                // Hueco libre delante de la asignación.
                rg.size = start - rg.offset;
                auto it = block->ranges.insert(block->ranges.begin() + static_cast<std::ptrdiff_t>(i + 1),
                                               Range{start, size, false});
                if (end < oldEnd) {
                    block->ranges.insert(it + 1, Range{end, oldEnd - end, true});
                }
            } else {
                // La asignación empieza en el inicio del hueco.
                rg.free = false;
                rg.size = size;
                if (end < oldEnd) {
                    block->ranges.insert(block->ranges.begin() + static_cast<std::ptrdiff_t>(i + 1),
                                         Range{end, oldEnd - end, true});
                }
            }
            return Allocation{block->memory, start, size};
        }
    }

    // Bloque nuevo: del tamaño del hint o exacto si el recurso es mayor.
    const VkDeviceSize hint = blockHint(props);
    const VkDeviceSize needed = alignUp(size, 4096) + align;
    const VkDeviceSize blockSize = alignUp(std::max(hint, needed), 65536);
    Block* block = createBlock(typeIndex, blockSize, false, tag);

    const VkDeviceSize start = alignUp(0, align);
    const VkDeviceSize end = start + size;
    Range& rg = block->ranges[0];
    if (start > 0) {
        rg.size = start;
        block->ranges.push_back(Range{start, size, false});
        if (end < blockSize) block->ranges.push_back(Range{end, blockSize - end, true});
    } else {
        rg.free = false;
        rg.size = size;
        if (end < blockSize) block->ranges.push_back(Range{end, blockSize - end, true});
    }
    return Allocation{block->memory, start, size};
}

void GpuAllocator::free(const Allocation& alloc) {
    if (alloc.memory == VK_NULL_HANDLE) return;
    for (auto& bp : m_blocks) {
        Block* block = bp.get();
        if (block->memory != alloc.memory) continue;

        if (block->dedicated) {
            vkFreeMemory(m_device, block->memory, nullptr);
            m_committedBytes -= block->size;
            m_blocks.erase(std::remove_if(m_blocks.begin(), m_blocks.end(),
                                          [block](const std::unique_ptr<Block>& b) { return b.get() == block; }),
                           m_blocks.end());
            return;
        }

        for (size_t i = 0; i < block->ranges.size(); ++i) {
            Range& rg = block->ranges[i];
            if (!rg.free && rg.offset == alloc.offset) {
                rg.free = true;
                // Fusionar con el hueco siguiente y el anterior.
                if (i + 1 < block->ranges.size() && block->ranges[i + 1].free) {
                    rg.size += block->ranges[i + 1].size;
                    block->ranges.erase(block->ranges.begin() + static_cast<std::ptrdiff_t>(i + 1));
                }
                if (i > 0 && block->ranges[i - 1].free) {
                    block->ranges[i - 1].size += rg.size;
                    block->ranges.erase(block->ranges.begin() + static_cast<std::ptrdiff_t>(i));
                }
                break;
            }
        }

        const bool allFree = block->ranges.size() == 1 && block->ranges[0].free;
        if (allFree) {
            vkFreeMemory(m_device, block->memory, nullptr);
            m_committedBytes -= block->size;
            m_blocks.erase(std::remove_if(m_blocks.begin(), m_blocks.end(),
                                          [block](const std::unique_ptr<Block>& b) { return b.get() == block; }),
                           m_blocks.end());
        }
        return;
    }
}

} // namespace glados::render::vk
