#include "vk_ssbo.h"
#include "vk_context.h"

#include <cstring>

namespace sleek
{
    namespace driver
    {
        static uint32_t memory_index(VkPhysicalDevice gpu, uint32_t bits, VkMemoryPropertyFlags flags)
        {
            VkPhysicalDeviceMemoryProperties props;
            vkGetPhysicalDeviceMemoryProperties(gpu, &props);
            for(uint32_t i = 0; i < props.memoryTypeCount; ++i)
            {
                if((bits & (1u << i)) && (props.memoryTypes[i].propertyFlags & flags) == flags)
                    return i;
            }
            return ~0u;
        }

        vk_ssbo::vk_ssbo(const vk_context *c, u32 bytes, VAO_ALIGNMENT u) noexcept
            : ssbo(bytes, u), cx(c), buffer(VK_NULL_HANDLE), memory(VK_NULL_HANDLE), mapped(nullptr)
        {
            update();
        }

        vk_ssbo::~vk_ssbo() noexcept
        {
            release();
        }

        void vk_ssbo::release() noexcept
        {
            if(!cx || !cx->getDevice())
                return;
            VkDevice device = cx->getDevice();
            if(mapped)
            {
                vkUnmapMemory(device, memory);
                mapped = nullptr;
            }
            //! important: a submitted command buffer may still read or write this buffer.
            if(buffer || memory)
                vkDeviceWaitIdle(device);
            if(buffer) vkDestroyBuffer(device, buffer, nullptr);
            if(memory) vkFreeMemory(device, memory, nullptr);
            buffer = VK_NULL_HANDLE;
            memory = VK_NULL_HANDLE;
        }

        void vk_ssbo::resize(u32 s) noexcept
        {
            ssbo::resize(s);
            update();
        }

        void vk_ssbo::update() noexcept
        {
            release();
            if(!cx || !cx->getDevice() || !size)
                return;

            VkBufferCreateInfo bi = {};
            bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
            bi.size = size;
            bi.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
            if(vkCreateBuffer(cx->getDevice(), &bi, nullptr, &buffer) != VK_SUCCESS)
                return;

            VkMemoryRequirements req;
            vkGetBufferMemoryRequirements(cx->getDevice(), buffer, &req);
            VkMemoryAllocateInfo ai = {};
            ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            ai.allocationSize = req.size;
            ai.memoryTypeIndex = memory_index(
                cx->getGpu(), req.memoryTypeBits,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            if(ai.memoryTypeIndex == ~0u || vkAllocateMemory(cx->getDevice(), &ai, nullptr, &memory) != VK_SUCCESS)
                return;
            vkBindBufferMemory(cx->getDevice(), buffer, memory, 0);
            vkMapMemory(cx->getDevice(), memory, 0, size, 0, &mapped);
        }

        void vk_ssbo::bind() noexcept
        {
            bind(binding);
        }

        void vk_ssbo::bind(int point) noexcept
        {
            binding = point;
        }

        void vk_ssbo::unbind() noexcept
        {
        }

        void vk_ssbo::write(const void *data, u32 bytes, u32 offset) noexcept
        {
            if(!mapped || !data || offset >= size)
                return;
            if(offset + bytes > size)
                bytes = size - offset;
            std::memcpy((u8*)mapped + offset, data, bytes);
        }
    }
}
