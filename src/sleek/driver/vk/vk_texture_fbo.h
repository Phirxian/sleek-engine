#ifndef VK_TEXTURE_FBO
#define VK_TEXTURE_FBO

#include "vk.h"
#include "../identifier.h"
#include "../texture.h"

namespace sleek
{
    namespace driver
    {
        class vk_context;
        class fbo;

        class vk_texture_fbo : public identifier
        {
            public:
                vk_texture_fbo(const vk_context*, fbo*, const math::vec2i &size, u32 attachment, TextureFormat) noexcept;
                virtual ~vk_texture_fbo() noexcept;

                virtual HARDWARE_IDENTIFIER_TYPE getType() const noexcept { return HIT_TEXTURE; }

                virtual void* getHardwareTarget() const noexcept { return (void*)(uintptr_t)image; }
                virtual void* getHardwareLink() const noexcept { return (void*)(uintptr_t)view; }

                VkImageView getView() const noexcept { return view; }
                VkFormat getFormat() const noexcept { return format; }

                virtual void resize(const math::vec2i &) noexcept;
                virtual void update() noexcept;
                virtual void bind() noexcept;
                virtual void unbind() noexcept;
            private:
                void release() noexcept;
                bool allocate(const math::vec2i &) noexcept;

                const vk_context *cx;
                math::vec2i size;
                u32 attachment;
                TextureFormat source_format;
                VkImage image;
                VkImageView view;
                VkDeviceMemory memory;
                VkFormat format;
        };
    }
}

#endif
