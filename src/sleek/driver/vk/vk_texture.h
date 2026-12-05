#ifndef VK_TEXTURE
#define VK_TEXTURE

#include "vk.h"
#include "../identifier.h"
#include "../texture.h"

namespace sleek
{
    namespace driver
    {
        class vk_context;
        class texture_array;
        class texture3d;

        class vk_texture : public identifier
        {
            public:
                vk_texture(const vk_context*, texture*) noexcept;
                vk_texture(const vk_context*, texture_array*) noexcept;
                vk_texture(const vk_context*, texture3d*) noexcept;
                vk_texture(const vk_context*, const math::vec2i&, TextureFormat) noexcept;
                virtual ~vk_texture() noexcept;

                virtual HARDWARE_IDENTIFIER_TYPE getType() const noexcept { return HIT_TEXTURE; }

                virtual void* getHardwareTarget() const noexcept { return (void*)(uintptr_t)image; }
                virtual void* getHardwareLink() const noexcept { return (void*)(uintptr_t)view; }

                VkImage getImage() const noexcept { return image; }
                VkImageView getView() const noexcept { return view; }
                VkFormat getFormat() const noexcept { return format; }

                virtual void update() noexcept;
                virtual void bind() noexcept;
                virtual void unbind() noexcept;
            protected:
                bool allocate(VkImageType, VkImageViewType, const math::vec3i &extent, u32 layers) noexcept;
                void release() noexcept;
                void upload(const void *pixels, VkDeviceSize bytes, const math::vec3i &extent, u32 layers) noexcept;

                const vk_context *cx;
                VkImage image;
                VkImageView view;
                VkDeviceMemory memory;
                VkFormat format;
                math::vec3i extent;
                u32 layers;
                enum { src_2d, src_array, src_3d, src_blank } source;
        };
    }
}

#endif
