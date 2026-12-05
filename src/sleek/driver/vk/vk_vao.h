#ifndef VK_VAO
#define VK_VAO

#include "vk.h"
#include "../mesh.h"

#include <vector>

namespace sleek
{
    namespace driver
    {
        class vk_context;

        class vk_vao : public identifier
        {
            public:
                vk_vao(const vk_context*, mesh*, VAO_ALIGNMENT, VAO_ALIGNMENT) noexcept;
                virtual ~vk_vao() noexcept;

                virtual HARDWARE_IDENTIFIER_TYPE getType() const noexcept { return HIT_VAO; }

                virtual void* getHardwareTarget() const noexcept { return (void*)(uintptr_t)vbo; }
                virtual void* getHardwareLink() const noexcept { return (void*)(uintptr_t)ebo; }

                virtual void bind() noexcept;
                virtual void unbind() noexcept;
                virtual void update() noexcept;

                u32 getIndexCount() const noexcept { return index_count; }
                VkBuffer getVertexBuffer() const noexcept { return vbo; }
                VkBuffer getIndexBuffer() const noexcept { return ebo; }
                u32 getExtraCount() const noexcept { return (u32)extra.size(); }
                VkBuffer getExtraBuffer(u32 i) const noexcept { return i < extra.size() ? extra[i] : VK_NULL_HANDLE; }
            protected:
                bool upload(VkBuffer &buffer, VkDeviceMemory &memory, VkDeviceSize bytes, const void *data, VkBufferUsageFlags usage) noexcept;

                const vk_context *cx;
                VAO_ALIGNMENT vert_usage;
                VAO_ALIGNMENT element_usage;
                VkBuffer vbo;
                VkBuffer ebo;
                VkDeviceMemory vbo_memory;
                VkDeviceMemory ebo_memory;
                std::vector<VkBuffer> extra;
                std::vector<VkDeviceMemory> extra_memory;
                u32 index_count;
                bool bound;
        };
    }
}

#endif
