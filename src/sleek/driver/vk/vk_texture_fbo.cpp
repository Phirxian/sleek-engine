#include "vk_texture_fbo.h"
#include "vk_context.h"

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

        static VkFormat vk_format(TextureFormat fmt)
        {
            switch(fmt)
            {
                case TXFMT_LUMINANCE: return VK_FORMAT_R8_UNORM;
                case TXFMT_LUMINANCE_ALPHA: return VK_FORMAT_R8G8_UNORM;
                case TXFMT_RGB: return VK_FORMAT_R8G8B8A8_UNORM;
                case TXFMT_RGBA: return VK_FORMAT_R8G8B8A8_UNORM;
                case TXFMT_LUMINANCE_32F: return VK_FORMAT_R32_SFLOAT;
                case TXFMT_LUMINANCE_ALPHA_32F: return VK_FORMAT_R32G32_SFLOAT;
                case TXFMT_RGB_32F: return VK_FORMAT_R32G32B32A32_SFLOAT;
                case TXFMT_RGBA_32F: return VK_FORMAT_R32G32B32A32_SFLOAT;
            }
            return VK_FORMAT_R8G8B8A8_UNORM;
        }

        vk_texture_fbo::vk_texture_fbo(const vk_context *c, fbo *owner, const math::vec2i &s, u32 slot, TextureFormat fmt) noexcept
            : identifier(owner), cx(c), size(s), attachment(slot), source_format(fmt),
              image(VK_NULL_HANDLE), view(VK_NULL_HANDLE), memory(VK_NULL_HANDLE), format(vk_format(fmt))
        {
            allocate(s);
        }

        vk_texture_fbo::~vk_texture_fbo() noexcept
        {
            release();
        }

        void vk_texture_fbo::release() noexcept
        {
            if(!cx || !cx->getDevice())
                return;
            VkDevice device = cx->getDevice();
            //! important: the previous frame may still be sampling this attachment.
            if(view || image || memory)
                vkDeviceWaitIdle(device);
            if(view) vkDestroyImageView(device, view, nullptr);
            if(image) vkDestroyImage(device, image, nullptr);
            if(memory) vkFreeMemory(device, memory, nullptr);
            view = VK_NULL_HANDLE;
            image = VK_NULL_HANDLE;
            memory = VK_NULL_HANDLE;
        }

        bool vk_texture_fbo::allocate(const math::vec2i &s) noexcept
        {
            release();
            size = s;
            if(!cx || !cx->getDevice() || s.x <= 0 || s.y <= 0)
                return false;

            VkImageCreateInfo ii = {};
            ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
            ii.imageType = VK_IMAGE_TYPE_2D;
            ii.format = format;
            ii.extent = { (uint32_t)s.x, (uint32_t)s.y, 1 };
            ii.mipLevels = 1;
            ii.arrayLayers = 1;
            ii.samples = VK_SAMPLE_COUNT_1_BIT;
            ii.tiling = VK_IMAGE_TILING_OPTIMAL;
            ii.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
            ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            if(vkCreateImage(cx->getDevice(), &ii, nullptr, &image) != VK_SUCCESS)
                return false;

            VkMemoryRequirements req;
            vkGetImageMemoryRequirements(cx->getDevice(), image, &req);
            VkMemoryAllocateInfo ai = {};
            ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            ai.allocationSize = req.size;
            ai.memoryTypeIndex = memory_index(cx->getGpu(), req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
            if(ai.memoryTypeIndex == ~0u || vkAllocateMemory(cx->getDevice(), &ai, nullptr, &memory) != VK_SUCCESS)
                return false;
            vkBindImageMemory(cx->getDevice(), image, memory, 0);

            VkImageViewCreateInfo vi = {};
            vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            vi.image = image;
            vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
            vi.format = format;
            if(format == VK_FORMAT_R8_UNORM || format == VK_FORMAT_R32_SFLOAT)
            {
                vi.components.r = VK_COMPONENT_SWIZZLE_R;
                vi.components.g = VK_COMPONENT_SWIZZLE_R;
                vi.components.b = VK_COMPONENT_SWIZZLE_R;
                vi.components.a = VK_COMPONENT_SWIZZLE_ONE;
            }
            else if(format == VK_FORMAT_R8G8_UNORM || format == VK_FORMAT_R32G32_SFLOAT)
            {
                vi.components.r = VK_COMPONENT_SWIZZLE_R;
                vi.components.g = VK_COMPONENT_SWIZZLE_R;
                vi.components.b = VK_COMPONENT_SWIZZLE_R;
                vi.components.a = VK_COMPONENT_SWIZZLE_G;
            }
            vi.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            vi.subresourceRange.levelCount = 1;
            vi.subresourceRange.layerCount = 1;
            return vkCreateImageView(cx->getDevice(), &vi, nullptr, &view) == VK_SUCCESS;
        }

        void vk_texture_fbo::resize(const math::vec2i &s) noexcept
        {
            allocate(s);
        }

        void vk_texture_fbo::update() noexcept
        {
        }

        void vk_texture_fbo::bind() noexcept
        {
        }

        void vk_texture_fbo::unbind() noexcept
        {
        }
    }
}
