#ifndef VK_SSBO
#define VK_SSBO

#include "vk.h"
#include "../ssbo.h"

namespace sleek
{
    namespace driver
    {
        class vk_context;

        class vk_ssbo : public ssbo
        {
            public:
                vk_ssbo(const vk_context*, u32 size, VAO_ALIGNMENT usage = VAO_DYNAMIC) noexcept;
                virtual ~vk_ssbo() noexcept;

                virtual void* getHardwareTarget() const noexcept { return (void*)(uintptr_t)buffer; }
                virtual void* getHardwareLink() const noexcept { return (void*)(uintptr_t)buffer; }

                VkBuffer getBuffer() const noexcept { return buffer; }

                virtual void resize(u32 size) noexcept;
                virtual void update() noexcept;
                virtual void bind() noexcept;
                virtual void bind(int binding) noexcept;
                virtual void unbind() noexcept;
                virtual void write(const void *data, u32 size, u32 offset = 0) noexcept;
            private:
                void release() noexcept;

                const vk_context *cx;
                VkBuffer buffer;
                VkDeviceMemory memory;
                void *mapped;
        };
    }
}

#endif
