#include "vk_fbo.h"
#include "vk_context.h"
#include "vk_texture_fbo.h"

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

        vk_fbo::vk_fbo(const vk_context *c, const math::vec2i &s, const std::vector<TextureFormat> &a, bool depthbuffer) noexcept
            : fbo(s, a, depthbuffer), cx(c),
              renderpass(VK_NULL_HANDLE), framebuffer(VK_NULL_HANDLE),
              depth(VK_NULL_HANDLE), depth_view(VK_NULL_HANDLE), depth_memory(VK_NULL_HANDLE),
              active(false)
        {
            update();
        }

        vk_fbo::~vk_fbo() noexcept
        {
            if(active)
                unbind();
            for(auto *tex : textures)
                delete tex;
            textures.clear();
            release();
        }

        void vk_fbo::release() noexcept
        {
            if(!cx || !cx->getDevice())
                return;
            VkDevice device = cx->getDevice();
            if(framebuffer) vkDestroyFramebuffer(device, framebuffer, nullptr);
            if(renderpass) vkDestroyRenderPass(device, renderpass, nullptr);
            if(depth_view) vkDestroyImageView(device, depth_view, nullptr);
            if(depth) vkDestroyImage(device, depth, nullptr);
            if(depth_memory) vkFreeMemory(device, depth_memory, nullptr);
            framebuffer = VK_NULL_HANDLE;
            renderpass = VK_NULL_HANDLE;
            depth_view = VK_NULL_HANDLE;
            depth = VK_NULL_HANDLE;
            depth_memory = VK_NULL_HANDLE;
        }

        void vk_fbo::update() noexcept
        {
            if(active)
                unbind();
            for(auto *tex : textures)
                delete tex;
            textures.clear();
            release();
            if(!cx || !cx->getDevice() || size.x <= 0 || size.y <= 0)
                return;

            std::vector<VkFormat> formats;
            std::vector<VkImageView> views;
            for(u32 i = 0; i < attachment.size(); ++i)
            {
                auto *tex = new vk_texture_fbo(cx, this, size, i, attachment[i]);
                textures.push_back(tex);
                formats.push_back(tex->getFormat());
                views.push_back(tex->getView());
            }

            if(usedepth)
            {
                VkImageCreateInfo ii = {};
                ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
                ii.imageType = VK_IMAGE_TYPE_2D;
                ii.format = VK_FORMAT_D32_SFLOAT;
                ii.extent = { (uint32_t)size.x, (uint32_t)size.y, 1 };
                ii.mipLevels = 1;
                ii.arrayLayers = 1;
                ii.samples = VK_SAMPLE_COUNT_1_BIT;
                ii.tiling = VK_IMAGE_TILING_OPTIMAL;
                ii.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
                ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
                if(vkCreateImage(cx->getDevice(), &ii, nullptr, &depth) == VK_SUCCESS)
                {
                    VkMemoryRequirements req;
                    vkGetImageMemoryRequirements(cx->getDevice(), depth, &req);
                    VkMemoryAllocateInfo ai = {};
                    ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
                    ai.allocationSize = req.size;
                    ai.memoryTypeIndex = memory_index(cx->getGpu(), req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
                    if(ai.memoryTypeIndex != ~0u && vkAllocateMemory(cx->getDevice(), &ai, nullptr, &depth_memory) == VK_SUCCESS)
                    {
                        vkBindImageMemory(cx->getDevice(), depth, depth_memory, 0);
                        VkImageViewCreateInfo vi = {};
                        vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
                        vi.image = depth;
                        vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
                        vi.format = VK_FORMAT_D32_SFLOAT;
                        vi.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
                        vi.subresourceRange.levelCount = 1;
                        vi.subresourceRange.layerCount = 1;
                        vkCreateImageView(cx->getDevice(), &vi, nullptr, &depth_view);
                        views.push_back(depth_view);
                    }
                }
            }

            std::vector<VkAttachmentDescription> desc(views.size());
            std::vector<VkAttachmentReference> color_refs;
            for(size_t i = 0; i < formats.size(); ++i)
            {
                desc[i].format = formats[i];
                desc[i].samples = VK_SAMPLE_COUNT_1_BIT;
                desc[i].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
                desc[i].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
                desc[i].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
                desc[i].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
                desc[i].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
                desc[i].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                color_refs.push_back({ (uint32_t)i, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL });
            }
            VkAttachmentReference depth_ref = { (uint32_t)formats.size(), VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
            if(depth_view)
            {
                auto &d = desc[formats.size()];
                d.format = VK_FORMAT_D32_SFLOAT;
                d.samples = VK_SAMPLE_COUNT_1_BIT;
                d.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
                d.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
                d.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
                d.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
                d.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
                d.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            }

            VkSubpassDescription sub = {};
            sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
            sub.colorAttachmentCount = (uint32_t)color_refs.size();
            sub.pColorAttachments = color_refs.data();
            if(depth_view)
                sub.pDepthStencilAttachment = &depth_ref;

            VkRenderPassCreateInfo rp = {};
            rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
            rp.attachmentCount = (uint32_t)desc.size();
            rp.pAttachments = desc.data();
            rp.subpassCount = 1;
            rp.pSubpasses = &sub;
            if(vkCreateRenderPass(cx->getDevice(), &rp, nullptr, &renderpass) != VK_SUCCESS)
                return;

            VkFramebufferCreateInfo fi = {};
            fi.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            fi.renderPass = renderpass;
            fi.attachmentCount = (uint32_t)views.size();
            fi.pAttachments = views.data();
            fi.width = (uint32_t)size.x;
            fi.height = (uint32_t)size.y;
            fi.layers = 1;
            vkCreateFramebuffer(cx->getDevice(), &fi, nullptr, &framebuffer);
        }

        void vk_fbo::bind() noexcept
        {
            bind(0);
        }

        void vk_fbo::bind(int) noexcept
        {
            if(!cx || !renderpass || !framebuffer)
                return;
            std::vector<VkClearValue> clears(textures.size() + (depth_view ? 1 : 0));
            for(size_t i = 0; i < textures.size(); ++i)
            {
                clears[i].color.float32[0] = color.red / 255.f;
                clears[i].color.float32[1] = color.green / 255.f;
                clears[i].color.float32[2] = color.blue / 255.f;
                clears[i].color.float32[3] = color.alpha / 255.f;
            }
            if(depth_view)
                clears.back().depthStencil = { 1.f, 0 };
            VkExtent2D extent = { (uint32_t)size.x, (uint32_t)size.y };
            const_cast<vk_context*>(cx)->beginExternalPass(renderpass, framebuffer, extent, clears.data(), (uint32_t)clears.size(), (uint32_t)textures.size(), depth_view != VK_NULL_HANDLE);
            active = true;
        }

        void vk_fbo::unbind() noexcept
        {
            if(!active)
                return;
            const_cast<vk_context*>(cx)->beginSwapchainPass(false);
            active = false;
        }
    }
}
