#ifndef VK_FBO
#define VK_FBO

#include "vk.h"
#include "../fbo.h"

namespace sleek
{
    namespace driver
    {
        class vk_context;

        class vk_fbo : public fbo
        {
            public:
                vk_fbo(const vk_context*, const math::vec2i &size, const std::vector<TextureFormat> &, bool depthbuffer = true) noexcept;
                virtual ~vk_fbo() noexcept;

                virtual void* getHardwareTarget() const noexcept { return (void*)(uintptr_t)renderpass; }
                virtual void* getHardwareLink() const noexcept { return (void*)(uintptr_t)framebuffer; }

                virtual void update() noexcept;
                virtual void bind() noexcept;
                virtual void bind(int i) noexcept;
                virtual void unbind() noexcept override;
            protected:
                void release() noexcept;

                const vk_context *cx;
                VkRenderPass renderpass;
                VkFramebuffer framebuffer;
                VkImage depth;
                VkImageView depth_view;
                VkDeviceMemory depth_memory;
                bool active;
        };
    }
}

#endif
