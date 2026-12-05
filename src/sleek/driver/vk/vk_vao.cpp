#include "vk_vao.h"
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

        vk_vao::vk_vao(const vk_context *c, mesh *o, VAO_ALIGNMENT v, VAO_ALIGNMENT e) noexcept
            : identifier(o), cx(c), vert_usage(v), element_usage(e),
              vbo(VK_NULL_HANDLE), ebo(VK_NULL_HANDLE),
              vbo_memory(VK_NULL_HANDLE), ebo_memory(VK_NULL_HANDLE),
              index_count(0), bound(false)
        {
        }

        vk_vao::~vk_vao() noexcept
        {
            if(!cx || !cx->getDevice())
                return;
            VkDevice device = cx->getDevice();
            if(vbo) vkDestroyBuffer(device, vbo, nullptr);
            if(ebo) vkDestroyBuffer(device, ebo, nullptr);
            if(vbo_memory) vkFreeMemory(device, vbo_memory, nullptr);
            if(ebo_memory) vkFreeMemory(device, ebo_memory, nullptr);
            for(auto b : extra) if(b) vkDestroyBuffer(device, b, nullptr);
            for(auto m : extra_memory) if(m) vkFreeMemory(device, m, nullptr);
        }

        bool vk_vao::upload(VkBuffer &buffer, VkDeviceMemory &memory, VkDeviceSize bytes, const void *data, VkBufferUsageFlags usage) noexcept
        {
            VkDevice device = cx->getDevice();
            if(buffer) vkDestroyBuffer(device, buffer, nullptr);
            if(memory) vkFreeMemory(device, memory, nullptr);
            buffer = VK_NULL_HANDLE;
            memory = VK_NULL_HANDLE;
            if(!bytes)
                return true;

            VkBufferCreateInfo bi = {};
            bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
            bi.size = bytes;
            bi.usage = usage;
            if(vkCreateBuffer(device, &bi, nullptr, &buffer) != VK_SUCCESS)
                return false;

            VkMemoryRequirements req;
            vkGetBufferMemoryRequirements(device, buffer, &req);
            VkMemoryPropertyFlags flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
            if(vert_usage == VAO_STATIC && usage == VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)
                flags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
            (void)element_usage;

            VkMemoryAllocateInfo ai = {};
            ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            ai.allocationSize = req.size;
            ai.memoryTypeIndex = memory_index(cx->getGpu(), req.memoryTypeBits, flags);
            if(ai.memoryTypeIndex == ~0u || vkAllocateMemory(device, &ai, nullptr, &memory) != VK_SUCCESS)
                return false;
            vkBindBufferMemory(device, buffer, memory, 0);

            void *mapped = nullptr;
            vkMapMemory(device, memory, 0, bytes, 0, &mapped);
            std::memcpy(mapped, data, bytes);
            vkUnmapMemory(device, memory);
            return true;
        }

        void vk_vao::update() noexcept
        {
            if(!cx || !cx->getDevice() || !owner)
                return;
            auto *m = static_cast<mesh*>(owner);
            VkDeviceSize vbytes = m->vertices.size() * sizeof(math::vertex);
            VkDeviceSize ibytes = m->indices.size() * sizeof(math::index<3>);
            index_count = (u32)m->indices.size() * 3;
            upload(vbo, vbo_memory, vbytes, m->vertices.data(), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
            upload(ebo, ebo_memory, ibytes, m->indices.data(), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);

            for(auto b : extra) if(b) vkDestroyBuffer(cx->getDevice(), b, nullptr);
            for(auto mem : extra_memory) if(mem) vkFreeMemory(cx->getDevice(), mem, nullptr);
            extra.clear();
            extra_memory.clear();
            extra.resize(m->datas.size(), VK_NULL_HANDLE);
            extra_memory.resize(m->datas.size(), VK_NULL_HANDLE);
            for(size_t i = 0; i < m->datas.size(); ++i)
            {
                auto &attr = m->datas[i];
                VkDeviceSize bytes = attr.element_size * attr.size;
                if(!attr.data || !bytes)
                    continue;
                upload(extra[i], extra_memory[i], bytes, attr.data, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
            }
        }

        void vk_vao::bind() noexcept
        {
            bound = true;
            if(!cx || !cx->isRecording() || !cx->isInsidePass() || !vbo)
                return;
            VkDeviceSize offset = 0;
            VkBuffer buffer = vbo;
            vkCmdBindVertexBuffers(cx->getCommandBuffer(), 0, 1, &buffer, &offset);
            if(ebo && index_count)
                vkCmdBindIndexBuffer(cx->getCommandBuffer(), ebo, 0, VK_INDEX_TYPE_UINT32);
        }

        void vk_vao::unbind() noexcept
        {
            bound = false;
        }
    }
}
