#include "vk_texture.h"
#include "vk_context.h"
#include "../texture_array.h"
#include "../texture3d.h"

#include <algorithm>
#include <cstring>
#include <vector>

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

        vk_texture::vk_texture(const vk_context *c, texture *tex) noexcept
            : identifier(tex), cx(c), image(VK_NULL_HANDLE), view(VK_NULL_HANDLE), memory(VK_NULL_HANDLE),
              format(VK_FORMAT_UNDEFINED), layers(1), source(src_2d)
        {
            update();
        }

        vk_texture::vk_texture(const vk_context *c, texture_array *tex) noexcept
            : identifier(tex), cx(c), image(VK_NULL_HANDLE), view(VK_NULL_HANDLE), memory(VK_NULL_HANDLE),
              format(VK_FORMAT_UNDEFINED), layers(1), source(src_array)
        {
            update();
        }

        vk_texture::vk_texture(const vk_context *c, texture3d *tex) noexcept
            : identifier(tex), cx(c), image(VK_NULL_HANDLE), view(VK_NULL_HANDLE), memory(VK_NULL_HANDLE),
              format(VK_FORMAT_UNDEFINED), layers(1), source(src_3d)
        {
            update();
        }

        vk_texture::vk_texture(const vk_context *c, const math::vec2i &size, TextureFormat fmt) noexcept
            : identifier(nullptr), cx(c), image(VK_NULL_HANDLE), view(VK_NULL_HANDLE), memory(VK_NULL_HANDLE),
              format(vk_format(fmt)), extent(size.x, size.y, 1), layers(1), source(src_blank)
        {
            allocate(VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, extent, 1);
        }

        vk_texture::~vk_texture() noexcept
        {
            release();
        }

        void vk_texture::release() noexcept
        {
            if(!cx || !cx->getDevice())
                return;
            VkDevice device = cx->getDevice();
            //! important: the previous frame may still be sampling this image.
            // Destroying it now makes the NVIDIA driver stall the X11 session.
            if(view || image || memory)
                vkDeviceWaitIdle(device);
            if(view) vkDestroyImageView(device, view, nullptr);
            if(image) vkDestroyImage(device, image, nullptr);
            if(memory) vkFreeMemory(device, memory, nullptr);
            view = VK_NULL_HANDLE;
            image = VK_NULL_HANDLE;
            memory = VK_NULL_HANDLE;
        }

        bool vk_texture::allocate(VkImageType type, VkImageViewType view_type, const math::vec3i &ext, u32 layer_count) noexcept
        {
            release();
            if(!cx || !cx->getDevice() || ext.x <= 0 || ext.y <= 0)
                return false;

            extent = ext;
            layers = layer_count;
            VkImageCreateInfo ii = {};
            ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
            ii.imageType = type;
            ii.format = format;
            ii.extent = { (uint32_t)ext.x, (uint32_t)ext.y, (uint32_t)std::max(1, ext.z) };
            ii.mipLevels = 1;
            ii.arrayLayers = layer_count;
            ii.samples = VK_SAMPLE_COUNT_1_BIT;
            ii.tiling = VK_IMAGE_TILING_OPTIMAL;
            ii.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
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
            vi.viewType = view_type;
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
            vi.subresourceRange.layerCount = layer_count;
            return vkCreateImageView(cx->getDevice(), &vi, nullptr, &view) == VK_SUCCESS;
        }

        void vk_texture::upload(const void *pixels, VkDeviceSize bytes, const math::vec3i &ext, u32 layer_count) noexcept
        {
            if(!pixels || !image || !cx->getDevice())
                return;

            VkBuffer staging = VK_NULL_HANDLE;
            VkDeviceMemory staging_memory = VK_NULL_HANDLE;
            VkBufferCreateInfo bi = {};
            bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
            bi.size = bytes;
            bi.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
            vkCreateBuffer(cx->getDevice(), &bi, nullptr, &staging);

            VkMemoryRequirements req;
            vkGetBufferMemoryRequirements(cx->getDevice(), staging, &req);
            VkMemoryAllocateInfo ai = {};
            ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            ai.allocationSize = req.size;
            ai.memoryTypeIndex = memory_index(cx->getGpu(), req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            if(ai.memoryTypeIndex == ~0u || vkAllocateMemory(cx->getDevice(), &ai, nullptr, &staging_memory) != VK_SUCCESS)
            {
                vkDestroyBuffer(cx->getDevice(), staging, nullptr);
                return;
            }
            vkBindBufferMemory(cx->getDevice(), staging, staging_memory, 0);
            void *mapped = nullptr;
            vkMapMemory(cx->getDevice(), staging_memory, 0, bytes, 0, &mapped);
            std::memcpy(mapped, pixels, bytes);
            vkUnmapMemory(cx->getDevice(), staging_memory);

            VkCommandPool pool = VK_NULL_HANDLE;
            VkCommandPoolCreateInfo pci = {};
            pci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
            pci.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
            pci.queueFamilyIndex = cx->getQueueFamily();
            vkCreateCommandPool(cx->getDevice(), &pci, nullptr, &pool);

            VkCommandBuffer cmd = VK_NULL_HANDLE;
            VkCommandBufferAllocateInfo cai = {};
            cai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
            cai.commandPool = pool;
            cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            cai.commandBufferCount = 1;
            vkAllocateCommandBuffers(cx->getDevice(), &cai, &cmd);

            VkCommandBufferBeginInfo begin = {};
            begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
            vkBeginCommandBuffer(cmd, &begin);

            VkImageMemoryBarrier to_dst = {};
            to_dst.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
            to_dst.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            to_dst.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            to_dst.image = image;
            to_dst.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            to_dst.subresourceRange.levelCount = 1;
            to_dst.subresourceRange.layerCount = layer_count;
            to_dst.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &to_dst);

            VkBufferImageCopy region = {};
            region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            region.imageSubresource.layerCount = layer_count;
            region.imageExtent = { (uint32_t)ext.x, (uint32_t)ext.y, (uint32_t)std::max(1, ext.z) };
            vkCmdCopyBufferToImage(cmd, staging, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

            VkImageMemoryBarrier to_sample = to_dst;
            to_sample.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            to_sample.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            to_sample.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            to_sample.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &to_sample);

            vkEndCommandBuffer(cmd);
            VkSubmitInfo submit = {};
            submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
            submit.commandBufferCount = 1;
            submit.pCommandBuffers = &cmd;
            vkQueueSubmit(cx->getQueue(), 1, &submit, VK_NULL_HANDLE);
            vkQueueWaitIdle(cx->getQueue());

            vkDestroyCommandPool(cx->getDevice(), pool, nullptr);
            vkDestroyBuffer(cx->getDevice(), staging, nullptr);
            vkFreeMemory(cx->getDevice(), staging_memory, nullptr);
        }

        static std::vector<u8> expand_rgb(const u8 *src, u32 pixels, u32 src_comp, u32 dst_comp, u32 element)
        {
            std::vector<u8> dst(pixels * dst_comp * element);
            for(u32 i = 0; i < pixels; ++i)
            {
                std::memcpy(dst.data() + i * dst_comp * element, src + i * src_comp * element, src_comp * element);
                if(element == 1)
                    dst[i * dst_comp + 3] = 255;
                else
                {
                    float one = 1.f;
                    std::memcpy(dst.data() + (i * dst_comp + 3) * element, &one, element);
                }
            }
            return dst;
        }

        void vk_texture::update() noexcept
        {
            if(source == src_blank || !cx)
                return;

            TextureFormat fmt = TXFMT_RGBA;
            const u8 *pixels = nullptr;
            u32 bytes = 0;
            math::vec3i ext(1, 1, 1);
            u32 layer_count = 1;
            VkImageType type = VK_IMAGE_TYPE_2D;
            VkImageViewType view_type = VK_IMAGE_VIEW_TYPE_2D;
            std::vector<u8> packed;

            if(source == src_2d)
            {
                auto *tex = static_cast<texture*>(owner);
                fmt = tex->getFormat();
                ext = { tex->getDimension().x, tex->getDimension().y, 1 };
                pixels = tex->getBuffer();
                bytes = tex->getBufferSize();
            }
            else if(source == src_array)
            {
                auto *tex = static_cast<texture_array*>(owner);
                fmt = tex->getFormat();
                layer_count = tex->count();
                ext = { tex->getDimension().x, tex->getDimension().y, 1 };
                view_type = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
                u32 slice = tex->getPitch() * (u32)ext.x * (u32)ext.y;
                packed.resize(slice * layer_count);
                for(u32 i = 0; i < layer_count; ++i)
                    std::memcpy(packed.data() + i * slice, tex->getBuffer((int)i), slice);
                pixels = packed.data();
                bytes = (u32)packed.size();
            }
            else
            {
                auto *tex = static_cast<texture3d*>(owner);
                fmt = tex->getFormat();
                ext = tex->getDimension();
                type = VK_IMAGE_TYPE_3D;
                view_type = VK_IMAGE_VIEW_TYPE_3D;
                pixels = tex->getBuffer();
                bytes = tex->getBufferSize();
            }

            format = vk_format(fmt);
            bool rgb = fmt == TXFMT_RGB || fmt == TXFMT_RGB_32F;
            if(rgb && pixels)
            {
                u32 element = (fmt == TXFMT_RGB_32F) ? 4u : 1u;
                u32 pixels_n = (u32)ext.x * (u32)ext.y * (u32)std::max(1, ext.z) * layer_count;
                packed = expand_rgb(pixels, pixels_n, 3, 4, element);
                pixels = packed.data();
                bytes = (u32)packed.size();
            }

            if(!allocate(type, view_type, ext, layer_count))
                return;
            upload(pixels, bytes, ext, type == VK_IMAGE_TYPE_3D ? 1 : layer_count);
        }

        void vk_texture::bind() noexcept
        {
        }

        void vk_texture::unbind() noexcept
        {
        }
    }
}
