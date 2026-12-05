#include "../../device/device.h"
#include "vk_context.h"
#include "vk_driver.h"
#include "vk_shader.h"
#include "vk_vao.h"
#include "../material.h"
#include "../rtype.h"

#include "glm/gtc/matrix_transform.hpp"

#include <shaderc/shaderc.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace sleek
{
    namespace driver
    {
        static constexpr u32 vertex_bytes = 4 * 1024 * 1024;

        static const char color_vertex_glsl[] =
            "#version 450\n"
            "layout(push_constant) uniform Push { mat4 mvp; } pc;\n"
            "layout(location = 0) in vec3 in_pos;\n"
            "layout(location = 1) in vec2 in_uv;\n"
            "layout(location = 2) in vec4 in_color;\n"
            "layout(location = 0) out vec4 out_color;\n"
            "layout(location = 1) out vec2 out_uv;\n"
            "void main() {\n"
            "    gl_Position = pc.mvp * vec4(in_pos, 1.0);\n"
            "    out_color = in_color;\n"
            "    out_uv = in_uv;\n"
            "}\n";

        static const char texture_fragment_glsl[] =
            "#version 450\n"
            "layout(set = 0, binding = 0) uniform sampler2D tex;\n"
            "layout(location = 0) in vec4 in_color;\n"
            "layout(location = 1) in vec2 in_uv;\n"
            "layout(location = 0) out vec4 out_color;\n"
            "void main() { out_color = in_color * texture(tex, in_uv); }\n";

        static std::vector<uint32_t> compile_glsl(const char *source, shaderc_shader_kind kind, const char *name)
        {
            std::vector<uint32_t> words;
            shaderc_compiler_t compiler = shaderc_compiler_initialize();
            shaderc_compile_options_t options = shaderc_compile_options_initialize();
            if(!compiler || !options)
            {
                printf("vulkan shader: shaderc init failed\n");
                if(options) shaderc_compile_options_release(options);
                if(compiler) shaderc_compiler_release(compiler);
                return words;
            }

            shaderc_compile_options_set_target_env(options, shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_0);
            shaderc_compile_options_set_optimization_level(options, shaderc_optimization_level_performance);
            shaderc_compilation_result_t result = shaderc_compile_into_spv(
                compiler, source, std::strlen(source), kind, name, "main", options);
            if(shaderc_result_get_compilation_status(result) != shaderc_compilation_status_success)
                printf("vulkan shader: %s\n", shaderc_result_get_error_message(result));
            else
            {
                size_t bytes = shaderc_result_get_length(result);
                words.resize(bytes / sizeof(uint32_t));
                std::memcpy(words.data(), shaderc_result_get_bytes(result), bytes);
            }
            shaderc_result_release(result);
            shaderc_compile_options_release(options);
            shaderc_compiler_release(compiler);
            return words;
        }

        static uint32_t memory_type(VkPhysicalDevice gpu, uint32_t bits, VkMemoryPropertyFlags flags)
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

        static math::mat4f ortho_y_up(float w, float h)
        {
            math::mat4f m(1.f);
            m[0][0] = 2.f / w;
            m[1][1] = 2.f / h;
            m[2][2] = 1.f;
            m[3][0] = -1.f;
            m[3][1] = -1.f;
            return m;
        }

        vk_driver::vk_driver(std::shared_ptr<device::Device> dev, std::shared_ptr<context> c) noexcept
            : driver(dev, c),
              layout(VK_NULL_HANDLE),
              pipe_points(VK_NULL_HANDLE), pipe_lines(VK_NULL_HANDLE),
              pipe_strip(VK_NULL_HANDLE), pipe_triangles(VK_NULL_HANDLE),
              vert_module(VK_NULL_HANDLE), frag_module(VK_NULL_HANDLE),
              vertices(VK_NULL_HANDLE), vertex_memory(VK_NULL_HANDLE),
              vertex_map(nullptr), vertex_offset(0), vertex_base(0), vertex_capacity(vertex_bytes),
              baked_stamp(0), baked_pass(VK_NULL_HANDLE), baked_colors(0), baked_depth(false),
              bound_pipe(VK_NULL_HANDLE), bound_set(VK_NULL_HANDLE), bound_width(0.f),
              resources_ready(false), wide_lines(false),
              set_layout(VK_NULL_HANDLE), pool(VK_NULL_HANDLE),
              sampler(VK_NULL_HANDLE), white_image(VK_NULL_HANDLE), white_view(VK_NULL_HANDLE),
              white_memory(VK_NULL_HANDLE)
        {
            projection.push_back(math::mat4f(1.f));
            model.push_back(math::mat4f(1.f));
            auto *vk = static_cast<vk_context*>(ctx.get());
            if(vk && vk->getDevice())
            {
                pipe_cache = std::make_unique<vk_pipeline_cache>(vk->getDevice());
                vk->setPipelineCache(pipe_cache.get());
            }
            ensureResources();
        }

        vk_driver::~vk_driver() noexcept
        {
            auto *vk = static_cast<vk_context*>(ctx.get());
            VkDevice device = vk->getDevice();
            if(!device)
                return;
            vkDeviceWaitIdle(device);
            if(vk->getPipelineCache() == pipe_cache.get())
                vk->setPipelineCache(nullptr);
            if(pipe_cache)
                pipe_cache->clear();
            pipe_cache.reset();
            if(layout) vkDestroyPipelineLayout(device, layout, nullptr);
            if(vert_module) vkDestroyShaderModule(device, vert_module, nullptr);
            if(frag_module) vkDestroyShaderModule(device, frag_module, nullptr);
            if(set_layout) vkDestroyDescriptorSetLayout(device, set_layout, nullptr);
            if(pool) vkDestroyDescriptorPool(device, pool, nullptr);
            if(sampler) vkDestroySampler(device, sampler, nullptr);
            if(white_view) vkDestroyImageView(device, white_view, nullptr);
            if(white_image) vkDestroyImage(device, white_image, nullptr);
            if(white_memory) vkFreeMemory(device, white_memory, nullptr);
            if(vertex_map) vkUnmapMemory(device, vertex_memory);
            if(vertices) vkDestroyBuffer(device, vertices, nullptr);
            if(vertex_memory) vkFreeMemory(device, vertex_memory, nullptr);
        }

        vk_driver::vtx vk_driver::colorOf(const math::pixel &c) noexcept
        {
            vtx v{};
            v.r = c.red / 255.f;
            v.g = c.green / 255.f;
            v.b = c.blue / 255.f;
            v.a = c.alpha / 255.f;
            return v;
        }

        math::mat4f vk_driver::mvp() const noexcept
        {
            if(mat && mat->effect)
            {
                auto *sh = dynamic_cast<vk_shader*>(mat->effect.get());
                math::mat4f model, view, proj;
                if(sh && sh->uniform("model", model) && sh->uniform("view", view) && sh->uniform("projection", proj))
                {
                    math::mat4f clip(1.f);
                    clip[1][1] = -1.f;
                    clip[2][2] = 0.5f;
                    clip[3][2] = 0.5f;
                    return clip * proj * view * model;
                }
            }
            return projection.back() * model.back();
        }

        bool vk_driver::ensureResources() const noexcept
        {
            if(resources_ready)
                return true;

            auto *vk = static_cast<vk_context*>(ctx.get());
            if(!vk || !vk->getDevice() || !pipe_cache)
                return false;

            VkDevice device = vk->getDevice();
            if(!vert_module || !frag_module)
            {
                auto vert = compile_glsl(color_vertex_glsl, shaderc_glsl_vertex_shader, "color.vert");
                auto frag = compile_glsl(texture_fragment_glsl, shaderc_glsl_fragment_shader, "texture.frag");
                if(vert.empty() || frag.empty())
                    return false;

                VkShaderModuleCreateInfo mi = {};
                mi.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
                mi.codeSize = vert.size() * 4;
                mi.pCode = vert.data();
                if(vkCreateShaderModule(device, &mi, nullptr, &vert_module) != VK_SUCCESS)
                    return false;
                mi.codeSize = frag.size() * 4;
                mi.pCode = frag.data();
                if(vkCreateShaderModule(device, &mi, nullptr, &frag_module) != VK_SUCCESS)
                    return false;
            }

            if(!set_layout)
            {
                VkDescriptorSetLayoutBinding binding = {};
                binding.binding = 0;
                binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                binding.descriptorCount = 1;
                binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
                VkDescriptorSetLayoutCreateInfo sl = {};
                sl.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
                sl.bindingCount = 1;
                sl.pBindings = &binding;
                if(vkCreateDescriptorSetLayout(device, &sl, nullptr, &set_layout) != VK_SUCCESS)
                    return false;

                VkPushConstantRange push = { VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(math::mat4f) };
                VkPipelineLayoutCreateInfo li = {};
                li.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
                li.setLayoutCount = 1;
                li.pSetLayouts = &set_layout;
                li.pushConstantRangeCount = 1;
                li.pPushConstantRanges = &push;
                if(vkCreatePipelineLayout(device, &li, nullptr, &layout) != VK_SUCCESS)
                    return false;

                VkDescriptorPoolSize pool_size = { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2048 };
                VkDescriptorPoolCreateInfo pi = {};
                pi.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
                pi.maxSets = 2048;
                pi.poolSizeCount = 1;
                pi.pPoolSizes = &pool_size;
                if(vkCreateDescriptorPool(device, &pi, nullptr, &pool) != VK_SUCCESS)
                    return false;

                VkSamplerCreateInfo sci = {};
                sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
                sci.magFilter = VK_FILTER_LINEAR;
                sci.minFilter = VK_FILTER_LINEAR;
                sci.addressModeU = sci.addressModeV = sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
                if(vkCreateSampler(device, &sci, nullptr, &sampler) != VK_SUCCESS)
                    return false;

                VkImageCreateInfo ii = {};
                ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
                ii.imageType = VK_IMAGE_TYPE_2D;
                ii.format = VK_FORMAT_R8G8B8A8_UNORM;
                ii.extent = { 1, 1, 1 };
                ii.mipLevels = 1;
                ii.arrayLayers = 1;
                ii.samples = VK_SAMPLE_COUNT_1_BIT;
                ii.tiling = VK_IMAGE_TILING_OPTIMAL;
                ii.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
                ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
                if(vkCreateImage(device, &ii, nullptr, &white_image) != VK_SUCCESS)
                    return false;
                VkMemoryRequirements ireq;
                vkGetImageMemoryRequirements(device, white_image, &ireq);
                VkMemoryAllocateInfo iai = {};
                iai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
                iai.allocationSize = ireq.size;
                iai.memoryTypeIndex = memory_type(vk->getGpu(), ireq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
                if(iai.memoryTypeIndex == ~0u || vkAllocateMemory(device, &iai, nullptr, &white_memory) != VK_SUCCESS)
                    return false;
                vkBindImageMemory(device, white_image, white_memory, 0);
                VkImageViewCreateInfo ivi = {};
                ivi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
                ivi.image = white_image;
                ivi.viewType = VK_IMAGE_VIEW_TYPE_2D;
                ivi.format = VK_FORMAT_R8G8B8A8_UNORM;
                ivi.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                ivi.subresourceRange.levelCount = 1;
                ivi.subresourceRange.layerCount = 1;
                if(vkCreateImageView(device, &ivi, nullptr, &white_view) != VK_SUCCESS)
                    return false;

                u8 pixel[4] = { 255, 255, 255, 255 };
                VkBuffer staging = VK_NULL_HANDLE;
                VkDeviceMemory staging_memory = VK_NULL_HANDLE;
                VkBufferCreateInfo sbi = {};
                sbi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
                sbi.size = 4;
                sbi.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
                vkCreateBuffer(device, &sbi, nullptr, &staging);
                VkMemoryRequirements sreq;
                vkGetBufferMemoryRequirements(device, staging, &sreq);
                VkMemoryAllocateInfo sai_mem = {};
                sai_mem.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
                sai_mem.allocationSize = sreq.size;
                sai_mem.memoryTypeIndex = memory_type(vk->getGpu(), sreq.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
                vkAllocateMemory(device, &sai_mem, nullptr, &staging_memory);
                vkBindBufferMemory(device, staging, staging_memory, 0);
                void *mapped = nullptr;
                vkMapMemory(device, staging_memory, 0, 4, 0, &mapped);
                std::memcpy(mapped, pixel, 4);
                vkUnmapMemory(device, staging_memory);

                VkCommandPool upload_pool = VK_NULL_HANDLE;
                VkCommandPoolCreateInfo pci = {};
                pci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
                pci.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
                pci.queueFamilyIndex = vk->getQueueFamily();
                vkCreateCommandPool(device, &pci, nullptr, &upload_pool);
                VkCommandBuffer upload = VK_NULL_HANDLE;
                VkCommandBufferAllocateInfo cai = {};
                cai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
                cai.commandPool = upload_pool;
                cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
                cai.commandBufferCount = 1;
                vkAllocateCommandBuffers(device, &cai, &upload);
                VkCommandBufferBeginInfo ubi = {};
                ubi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
                ubi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
                vkBeginCommandBuffer(upload, &ubi);
                VkImageMemoryBarrier to_dst = {};
                to_dst.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                to_dst.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
                to_dst.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                to_dst.image = white_image;
                to_dst.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                to_dst.subresourceRange.levelCount = 1;
                to_dst.subresourceRange.layerCount = 1;
                to_dst.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
                vkCmdPipelineBarrier(upload, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &to_dst);
                VkBufferImageCopy region = {};
                region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                region.imageSubresource.layerCount = 1;
                region.imageExtent = { 1, 1, 1 };
                vkCmdCopyBufferToImage(upload, staging, white_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
                VkImageMemoryBarrier to_sample = to_dst;
                to_sample.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                to_sample.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                to_sample.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
                to_sample.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
                vkCmdPipelineBarrier(upload, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &to_sample);
                vkEndCommandBuffer(upload);
                VkSubmitInfo upload_submit = {};
                upload_submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
                upload_submit.commandBufferCount = 1;
                upload_submit.pCommandBuffers = &upload;
                vkQueueSubmit(vk->getQueue(), 1, &upload_submit, VK_NULL_HANDLE);
                vkQueueWaitIdle(vk->getQueue());
                vkDestroyCommandPool(device, upload_pool, nullptr);
                vkDestroyBuffer(device, staging, nullptr);
                vkFreeMemory(device, staging_memory, nullptr);

                VkBufferCreateInfo bi = {};
                bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
                bi.size = vertex_capacity;
                bi.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
                if(vkCreateBuffer(device, &bi, nullptr, &vertices) != VK_SUCCESS)
                    return false;

                VkMemoryRequirements req;
                vkGetBufferMemoryRequirements(device, vertices, &req);
                VkMemoryAllocateInfo ai = {};
                ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
                ai.allocationSize = req.size;
                ai.memoryTypeIndex = memory_type(vk->getGpu(), req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
                if(ai.memoryTypeIndex == ~0u || vkAllocateMemory(device, &ai, nullptr, &vertex_memory) != VK_SUCCESS)
                    return false;
                vkBindBufferMemory(device, vertices, vertex_memory, 0);
                vkMapMemory(device, vertex_memory, 0, vertex_capacity, 0, &vertex_map);
            }

            VkPhysicalDeviceFeatures feat;
            vkGetPhysicalDeviceFeatures(vk->getGpu(), &feat);
            wide_lines = feat.wideLines;
            resources_ready = true;
            return true;
        }

        bool vk_driver::ensureBuiltinPipes() const noexcept
        {
            if(!ensureResources() || !pipe_cache)
                return false;

            auto *vk = static_cast<vk_context*>(ctx.get());
            VkRenderPass pass = vk->getActivePass() ? vk->getActivePass() : vk->getRenderPass();
            uint32_t colors = vk->getActivePass() ? vk->getActiveColors() : 1;
            bool depth = vk->getActivePass() ? vk->getActiveDepth() : false;
            if(!pass)
                return false;
            if(pipe_triangles && baked_pass == pass && baked_colors == colors && baked_depth == depth)
                return true;

            vk_pipeline_desc desc;
            desc.vert = vert_module;
            desc.frag = frag_module;
            desc.vert_entry = "main";
            desc.frag_entry = "main";
            desc.layout = layout;
            desc.pass = pass;
            desc.colors = colors;
            desc.depth = depth;
            desc.cull = VK_CULL_MODE_NONE;
            desc.depth_compare = VK_COMPARE_OP_LESS_OR_EQUAL;
            desc.alpha_blend = true;
            desc.dynamic_line_width = true;
            desc.verts = vk_pipeline_desc::vertex_layout::builtin;

            desc.topology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
            VkPipeline p0 = pipe_cache->acquire(desc);
            desc.topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
            VkPipeline p1 = pipe_cache->acquire(desc);
            desc.topology = VK_PRIMITIVE_TOPOLOGY_LINE_STRIP;
            VkPipeline p2 = pipe_cache->acquire(desc);
            desc.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            VkPipeline p3 = pipe_cache->acquire(desc);
            if(!p0 || !p1 || !p2 || !p3)
                return false;

            if(p0 != pipe_points || p1 != pipe_lines || p2 != pipe_strip || p3 != pipe_triangles)
                bound_pipe = VK_NULL_HANDLE;
            pipe_points = p0;
            pipe_lines = p1;
            pipe_strip = p2;
            pipe_triangles = p3;
            baked_pass = pass;
            baked_colors = colors;
            baked_depth = depth;
            return true;
        }

        VkPipeline vk_driver::builtinPipe(batch kind) const noexcept
        {
            if(kind == batch::points) return pipe_points;
            if(kind == batch::lines) return pipe_lines;
            if(kind == batch::line_strip) return pipe_strip;
            return pipe_triangles;
        }

        void vk_driver::updateScissor() const noexcept
        {
            auto *vk = static_cast<vk_context*>(ctx.get());
            if(!vk->isRecording())
                return;

            VkRect2D rect = {};
            rect.extent = vk->getExtent();
            if(scissor.size())
            {
                auto last = scissor.back();
                last = last.grow(1);
                auto size = last.getSize();
                rect.offset.x = last.upperleft.x;
                rect.offset.y = last.upperleft.y;
                rect.extent.width = (uint32_t)std::max(0, size.x);
                rect.extent.height = (uint32_t)std::max(0, size.y);
            }
            vkCmdSetScissor(vk->getCommandBuffer(), 0, 1, &rect);
        }

        void vk_driver::submit(batch kind, const vtx *data, u32 count, VkImageView view) const noexcept
        {
            if(!count || !ensureBuiltinPipes())
                return;

            auto *vk = static_cast<vk_context*>(ctx.get());
            if(!vk->isRecording())
                return;
            if(vk->getFrameStamp() != baked_stamp)
            {
                baked_stamp = vk->getFrameStamp();
                u32 span = vertex_capacity / vk_context::frames_in_flight;
                vertex_base = vk->getFrameSlot() * span;
                vertex_offset = vertex_base;
                bound_pipe = VK_NULL_HANDLE;
                bound_set = VK_NULL_HANDLE;
                bound_width = 0.f;
            }

            vtx local[6];
            std::vector<vtx> expanded;
            const vtx *srcv = data;
            u32 n = count;
            
            if(kind == batch::quads)
            {
                u32 quads = count / 4;
                vtx *dst = local;
                if(quads != 1)
                {
                    expanded.resize(quads * 6);
                    dst = expanded.data();
                }
                for(u32 q = 0; q < quads; ++q)
                {
                    const vtx *s = data + q * 4;
                    vtx *d = dst + q * 6;
                    d[0] = s[0]; d[1] = s[1]; d[2] = s[2];
                    d[3] = s[0]; d[4] = s[2]; d[5] = s[3];
                }
                srcv = dst;
                n = quads * 6;
                kind = batch::triangles;
            }
            if(!n)
                return;

            u32 bytes = n * (u32)sizeof(vtx);
            u32 span = vertex_capacity / vk_context::frames_in_flight;
            if(vertex_offset + bytes > vertex_base + span)
                return;

            std::memcpy((u8*)vertex_map + vertex_offset, srcv, bytes);

            VkImageView image_view = view ? view : white_view;
            VkPipeline pipe = builtinPipe(kind);
            if(!pipe)
                return;

            VkCommandBuffer cmd = vk->getCommandBuffer();
            float width = (wide_lines && mat) ? mat->psize : 1.f;
            if(width < 1.f) width = 1.f;

            math::mat4f xf = mvp();
            if(pipe != bound_pipe)
            {
                vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
                bound_pipe = pipe;
                VkExtent2D ext = vk->getActiveExtent().width ? vk->getActiveExtent() : vk->getExtent();
                VkViewport viewport = { 0, 0, (float)ext.width, (float)ext.height, 0.f, 1.f };
                vkCmdSetViewport(cmd, 0, 1, &viewport);
                vkCmdSetLineWidth(cmd, width);
                bound_width = width;
            }
            else if(width != bound_width)
            {
                vkCmdSetLineWidth(cmd, width);
                bound_width = width;
            }
            updateScissor();
            VkDescriptorSet dset = VK_NULL_HANDLE;
            for(auto &slot : desc_cache)
            {
                if(slot.view == image_view)
                {
                    dset = slot.set;
                    break;
                }
            }
            if(!dset)
            {
                VkDescriptorSetAllocateInfo alloc = {};
                alloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
                alloc.descriptorPool = pool;
                alloc.descriptorSetCount = 1;
                alloc.pSetLayouts = &set_layout;
                if(vkAllocateDescriptorSets(vk->getDevice(), &alloc, &dset) != VK_SUCCESS)
                {
                    desc_cache.clear();
                    vkResetDescriptorPool(vk->getDevice(), pool, 0);
                    if(vkAllocateDescriptorSets(vk->getDevice(), &alloc, &dset) != VK_SUCCESS)
                        return;
                }
                VkDescriptorImageInfo image = {};
                image.sampler = sampler;
                image.imageView = image_view;
                image.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                VkWriteDescriptorSet write = {};
                write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                write.dstSet = dset;
                write.descriptorCount = 1;
                write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                write.pImageInfo = &image;
                vkUpdateDescriptorSets(vk->getDevice(), 1, &write, 0, nullptr);
                desc_cache.push_back({ image_view, dset });
            }
            if(dset != bound_set)
            {
                vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &dset, 0, nullptr);
                bound_set = dset;
            }
            vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(xf), &xf);
            VkDeviceSize off = vertex_offset;
            vkCmdBindVertexBuffers(cmd, 0, 1, &vertices, &off);
            vkCmdDraw(cmd, n, 1, 0, 0);
            vertex_offset += bytes;
        }

        void vk_driver::pushScissor(math::aabbox2di box)
        {
            driver::pushScissor(box);
            updateScissor();
        }

        math::aabbox2di vk_driver::popScissor()
        {
            auto removed = driver::popScissor();
            updateScissor();
            return removed;
        }

        void vk_driver::clearScissor()
        {
            driver::clearScissor();
            updateScissor();
        }

        void vk_driver::beginTo2D() const noexcept
        {
            auto ext = static_cast<vk_context*>(ctx.get())->getExtent();
            float w = ext.width ? (float)ext.width : (float)ctx->getViewport().x;
            float h = ext.height ? (float)ext.height : (float)ctx->getViewport().y;
            if(w < 1.f) w = 1.f;
            if(h < 1.f) h = 1.f;
            projection.push_back(ortho_y_up(w, h));
            model.push_back(math::mat4f(1.f));
            static_cast<vk_context*>(ctx.get())->push2D();
            updateScissor();
        }

        void vk_driver::endFrom2D() const noexcept
        {
            if(projection.size() > 1) projection.pop_back();
            if(model.size() > 1) model.pop_back();
            static_cast<vk_context*>(ctx.get())->pop2D();
        }

        void vk_driver::ObjectRenderBegin() const noexcept
        {
            model.push_back(model.back());
            if(projection.size() == 1)
            {
                auto ext = static_cast<vk_context*>(ctx.get())->getExtent();
                float w = ext.width ? (float)ext.width : 1.f;
                float h = ext.height ? (float)ext.height : 1.f;
                projection[0] = ortho_y_up(w, h);
            }
            if(mat)
            {
                if(mat->callback)
                    mat->callback(mat.get());
                if(mat->effect)
                    mat->effect->update();
            }
        }

        void vk_driver::ObjectRenderEnd() const noexcept
        {
            if(model.size() > 1)
                model.pop_back();
        }

        void vk_driver::drawPixel(const math::vec2i pos, const math::pixel clr) const noexcept
        {
            ObjectRenderBegin();
            beginTo2D();
            vtx v = colorOf(clr);
            v.x = (float)pos.x; v.y = (float)pos.y;
            submit(batch::points, &v, 1);
            endFrom2D();
            ObjectRenderEnd();
        }

        void vk_driver::drawPixel(const math::vec3f pos, const math::pixel clr) const noexcept
        {
            if(!src->ready()) return;
            ObjectRenderBegin();
            vtx v = colorOf(clr);
            v.x = pos.x; v.y = pos.y; v.z = pos.z;
            submit(batch::points, &v, 1);
            ObjectRenderEnd();
        }

        void vk_driver::drawLine(const math::vec2i a, const math::vec2i b, const math::pixel clr) const noexcept
        {
            if(!src->ready()) return;
            ObjectRenderBegin();
            beginTo2D();
            vtx v[2] = { colorOf(clr), colorOf(clr) };
            v[0].x = (float)a.x; v[0].y = (float)a.y;
            v[1].x = (float)b.x; v[1].y = (float)b.y;
            submit(batch::lines, v, 2);
            endFrom2D();
            ObjectRenderEnd();
        }

        void vk_driver::drawLine(const math::vec3f a, const math::vec3f b, const math::pixel clr) const noexcept
        {
            if(!src->ready()) return;
            ObjectRenderBegin();
            vtx v[2] = { colorOf(clr), colorOf(clr) };
            v[0].x = a.x; v[0].y = a.y; v[0].z = a.z;
            v[1].x = b.x; v[1].y = b.y; v[1].z = b.z;
            submit(batch::lines, v, 2);
            ObjectRenderEnd();
        }

        void vk_driver::drawArc(const math::vec2i pos, u32 radius, u32 start, u32 end, const math::pixel clr) const noexcept
        {
            if(!src->ready())
                return;

            f32 p = std::sqrt((f32)radius * (f32)radius);
            math::vec2i prev(
                (s32)(std::sin(start * DegToRad) * radius + pos.x),
                (s32)(std::cos(start * DegToRad) * radius + pos.y)
            );
            for(f32 i = start + p; i < end + p; i += p)
            {
                math::vec2i next(
                    (s32)(std::sin(i * DegToRad) * radius + pos.x),
                    (s32)(std::cos(i * DegToRad) * radius + pos.y)
                );
                drawLine(prev, next, clr);
                prev = next;
            }
        }

        static void transform(std::vector<math::mat4f> &model, const math::vec3f &pos, const math::vec3f &rot, const math::vec3f &scl)
        {
            math::mat4f &m = model.back();
            m = glm::translate(m, glm::tvec3<f32, GLM_Precision>(pos.x, pos.y, pos.z));
            m = glm::rotate(m, rot.x * DegToRad, glm::tvec3<f32, GLM_Precision>(1, 0, 0));
            m = glm::rotate(m, rot.y * DegToRad, glm::tvec3<f32, GLM_Precision>(0, 1, 0));
            m = glm::rotate(m, rot.z * DegToRad, glm::tvec3<f32, GLM_Precision>(0, 0, 1));
            m = glm::scale(m, glm::tvec3<f32, GLM_Precision>(scl.x, scl.y, scl.z));
        }

        void vk_driver::drawCube(const math::aabbox2di c, const math::vec3f rot, const math::pixel upperleft, const math::pixel upperright, const math::pixel lowerleft, const math::pixel lowerright) const noexcept
        {
            if(!src->ready()) return;
            math::vec2i pos = c.getCenter();
            ObjectRenderBegin();
            beginTo2D();
            transform(model, { (f32)pos.x, (f32)pos.y, 0 }, rot, { (f32)c.getSize().x, (f32)c.getSize().y, 1 });
            vtx v[4];
            math::pixel corners[4] = { lowerleft, upperleft, upperright, lowerright };
            float xy[4][2] = { {-0.5f, 0.5f}, {-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f} };
            for(int i = 0; i < 4; ++i)
            {
                v[i] = colorOf(corners[i]);
                v[i].x = xy[i][0];
                v[i].y = xy[i][1];
            }
            batch kind = batch::quads;
            if(mat)
            {
                if(mat->mode == rmd_point) kind = batch::points;
                else if(mat->mode == rmd_line) kind = batch::lines;
                else if(mat->mode == rmd_line_loop) kind = batch::line_strip;
                else if(mat->mode == rmd_polygon) kind = batch::triangles;
            }
            if(kind == batch::line_strip)
            {
                vtx loop[5];
                for(int i = 0; i < 4; ++i) loop[i] = v[i];
                loop[4] = v[0];
                submit(kind, loop, 5);
            }
            else
                submit(kind, v, 4);
            endFrom2D();
            ObjectRenderEnd();
        }

        void vk_driver::drawCube(const math::aabbox2di c, const math::vec3f rot, const math::pixel clr) const noexcept
        {
            if(!src->ready()) return;
            math::vec2i pos = c.getCenter();
            ObjectRenderBegin();
            beginTo2D();
            transform(model, { (f32)pos.x, (f32)pos.y, 0 }, rot, { (f32)c.getSize().x, (f32)c.getSize().y, 1 });
            vtx v[4];
            float xy[4][2] = { {-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f} };
            for(int i = 0; i < 4; ++i)
            {
                v[i] = colorOf(clr);
                v[i].x = xy[i][0];
                v[i].y = xy[i][1];
            }
            bool outline = mat && (mat->wire == rwf_wireframe || mat->mode == rmd_line || mat->mode == rmd_line_loop);
            if(outline)
            {
                vtx loop[5];
                for(int i = 0; i < 4; ++i) loop[i] = v[i];
                loop[4] = v[0];
                submit(batch::line_strip, loop, 5);
            }
            else
                submit(batch::quads, v, 4);
            endFrom2D();
            ObjectRenderEnd();
        }

        void vk_driver::drawCube(const math::aabbox3df c, const math::vec3f rot, const math::pixel clr) const noexcept
        {
            if(!src->ready()) return;
            math::vec3f pos = c.getCenter();
            math::vec3f scl = c.getSize();
            ObjectRenderBegin();

            math::mat4f cube(1.f);
            cube = glm::translate(cube, glm::tvec3<f32, GLM_Precision>(pos.x, pos.y, pos.z));
            cube = glm::rotate(cube, rot.x * DegToRad, glm::tvec3<f32, GLM_Precision>(1.f, 0.f, 0.f));
            cube = glm::rotate(cube, rot.y * DegToRad, glm::tvec3<f32, GLM_Precision>(0.f, 1.f, 0.f));
            cube = glm::rotate(cube, rot.z * DegToRad, glm::tvec3<f32, GLM_Precision>(0.f, 0.f, 1.f));
            cube = glm::scale(cube, glm::tvec3<f32, GLM_Precision>(scl.x, scl.y, scl.z));

            math::mat4f saved_model(1.f);
            bool replaced = false;
            if(mat && mat->effect)
            {
                auto *sh = dynamic_cast<vk_shader*>(mat->effect.get());
                if(sh && sh->uniform("model", saved_model))
                {
                    mat->effect->setVariable("model", cube);
                    replaced = true;
                }
            }
            if(!replaced)
                transform(model, pos, rot, scl);
            static const float face[24][3] = {
                {-0.5f,-0.5f, 0.5f},{ 0.5f,-0.5f, 0.5f},{ 0.5f, 0.5f, 0.5f},{-0.5f, 0.5f, 0.5f},
                {-0.5f,-0.5f,-0.5f},{-0.5f, 0.5f,-0.5f},{ 0.5f, 0.5f,-0.5f},{ 0.5f,-0.5f,-0.5f},
                {-0.5f, 0.5f,-0.5f},{-0.5f, 0.5f, 0.5f},{ 0.5f, 0.5f, 0.5f},{ 0.5f, 0.5f,-0.5f},
                {-0.5f,-0.5f,-0.5f},{ 0.5f,-0.5f,-0.5f},{ 0.5f,-0.5f, 0.5f},{-0.5f,-0.5f, 0.5f},
                { 0.5f,-0.5f,-0.5f},{ 0.5f, 0.5f,-0.5f},{ 0.5f, 0.5f, 0.5f},{ 0.5f,-0.5f, 0.5f},
                {-0.5f,-0.5f,-0.5f},{-0.5f,-0.5f, 0.5f},{-0.5f, 0.5f, 0.5f},{-0.5f, 0.5f,-0.5f}
            };
            vtx v[24];
            for(int i = 0; i < 24; ++i)
            {
                v[i] = colorOf(clr);
                v[i].x = face[i][0];
                v[i].y = face[i][1];
                v[i].z = face[i][2];
            }
            submit(batch::quads, v, 24);
            if(replaced)
                mat->effect->setVariable("model", saved_model);
            ObjectRenderEnd();
        }

        void vk_driver::drawCube(const math::vec2i a, const math::vec2i b, const math::vec3f rot, const math::pixel clr) const noexcept
        {
            drawCube(math::aabbox2di(a, b), rot, clr);
        }

        void vk_driver::drawCube(const math::vec3f a, const math::vec3f b, const math::vec3f rot, const math::pixel clr) const noexcept
        {
            drawCube(math::aabbox3df(a, b), rot, clr);
        }

        void vk_driver::drawCircle(const math::vec2i pos, u32 radius, const math::pixel clr) const noexcept
        {
            math::vec2i start((s32)(std::sin(0.f) * radius), (s32)(std::cos(0.f) * radius));
            for(f32 i = 0; i < 360; i += 12)
            {
                math::vec2i end((s32)(std::sin(i * DegToRad) * radius), (s32)(std::cos(i * DegToRad) * radius));
                drawLine(start + pos, end + pos, clr);
                start = end;
            }
        }

        void vk_driver::drawPolygon(const math::vec2i a, const math::vec2i b, const math::vec2i c, const math::pixel clr) const noexcept
        {
            drawLine(a, b, clr);
            drawLine(b, c, clr);
            drawLine(c, a, clr);
        }

        void vk_driver::drawPolygon(const math::vec3f a, const math::vec3f b, const math::vec3f c, const math::pixel clr) const noexcept
        {
            drawLine(a, b, clr);
            drawLine(b, c, clr);
            drawLine(c, a, clr);
        }

        void vk_driver::drawPolygonList(const math::vec2i *a, u32 n, const math::vec2i pos, const math::vec3f rot, const math::pixel clr) const noexcept
        {
            if(!n) return;
            ObjectRenderBegin();
            beginTo2D();
            transform(model, { (f32)pos.x, (f32)pos.y, 0 }, rot, { 1, 1, 1 });
            std::vector<vtx> v(n);
            for(u32 i = 0; i < n; ++i)
            {
                v[i] = colorOf(clr);
                v[i].x = (float)a[i].x;
                v[i].y = (float)a[i].y;
            }
            batch kind = batch::triangles;
            if(mat)
            {
                if(mat->mode == rmd_point) kind = batch::points;
                else if(mat->mode == rmd_line) kind = batch::lines;
                else if(mat->mode == rmd_line_loop) kind = batch::line_strip;
                else if(mat->mode == rmd_quad) kind = batch::quads;
            }
            submit(kind, v.data(), n);
            endFrom2D();
            ObjectRenderEnd();
        }

        void vk_driver::drawPolygonList(const math::vec3f *a, u32 n, const math::vec3f pos, const math::vec3f rot, const math::pixel clr) const noexcept
        {
            if(!n) return;
            ObjectRenderBegin();
            transform(model, pos, rot, { 1, 1, 1 });
            std::vector<vtx> v(n);
            for(u32 i = 0; i < n; ++i)
            {
                v[i] = colorOf(clr);
                v[i].x = a[i].x;
                v[i].y = a[i].y;
                v[i].z = a[i].z;
            }
            batch kind = batch::triangles;
            if(mat)
            {
                if(mat->mode == rmd_point) kind = batch::points;
                else if(mat->mode == rmd_line) kind = batch::lines;
                else if(mat->mode == rmd_line_loop) kind = batch::line_strip;
                else if(mat->mode == rmd_quad) kind = batch::quads;
            }
            submit(kind, v.data(), n);
            ObjectRenderEnd();
        }

        void vk_driver::drawFBO(fbo *tex) const noexcept
        {
            if(!tex) return;
            ObjectRenderBegin();
            beginTo2D();
            transform(model, { 0, 0, 0 }, { 0, 0, 0 }, { (f32)tex->getSize().x, (f32)tex->getSize().y, 1 });
            vtx v[4];
            float xy[4][2] = { {0, 0}, {1, 0}, {1, 1}, {0, 1} };
            for(int i = 0; i < 4; ++i)
            {
                v[i] = colorOf({ 255, 255, 255, 255 });
                v[i].x = xy[i][0];
                v[i].y = xy[i][1];
                v[i].u = xy[i][0];
                v[i].v = xy[i][1];
            }
            VkImageView view = tex->getTexture(0) ? (VkImageView)(uintptr_t)tex->getTexture(0)->getHardwareLink() : VK_NULL_HANDLE;
            submit(batch::quads, v, 4, view);
            endFrom2D();
            ObjectRenderEnd();
        }

        void vk_driver::drawTexture(texture *tex, const math::vec2i pos, const math::vec3f rot, const math::vec2f uv, const math::pixel clr) const noexcept
        {
            if(!tex || !tex->getIdentifier()) return;
            ObjectRenderBegin();
            beginTo2D();
            transform(model, { (f32)pos.x, (f32)pos.y, 0 }, rot, { (f32)tex->getDimension().x, (f32)tex->getDimension().y, 1 });
            vtx v[4];
            float xy[4][2] = { {0, 0}, {1, 0}, {1, 1}, {0, 1} };
            for(int i = 0; i < 4; ++i)
            {
                v[i] = colorOf(clr);
                v[i].x = xy[i][0];
                v[i].y = xy[i][1];
                v[i].u = xy[i][0] * uv.x;
                v[i].v = xy[i][1] * uv.y;
            }
            submit(batch::quads, v, 4, (VkImageView)(uintptr_t)tex->getIdentifier()->getHardwareLink());
            endFrom2D();
            ObjectRenderEnd();
        }

        void vk_driver::drawTexture(texture *tex, const math::vec3f pos, const math::vec3f rot, const math::vec2f uv, const math::pixel clr) const noexcept
        {
            if(!tex || !tex->getIdentifier()) return;
            ObjectRenderBegin();
            transform(model, pos, rot, { (f32)tex->getDimension().x, (f32)tex->getDimension().y, 1 });
            vtx v[4];
            float xy[4][2] = { {-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f} };
            float st[4][2] = { {0, uv.y}, {uv.x, uv.y}, {uv.x, 0}, {0, 0} };
            for(int i = 0; i < 4; ++i)
            {
                v[i] = colorOf(clr);
                v[i].x = xy[i][0];
                v[i].y = xy[i][1];
                v[i].u = st[i][0];
                v[i].v = st[i][1];
            }
            submit(batch::quads, v, 4, (VkImageView)(uintptr_t)tex->getIdentifier()->getHardwareLink());
            ObjectRenderEnd();
        }

        void vk_driver::drawTextureScale(texture *tex, const math::vec2i pos, const math::vec3f rot, const math::vec3f scl, const math::vec2f uv, const math::pixel clr) const noexcept
        {
            if(!tex || !tex->getIdentifier()) return;
            ObjectRenderBegin();
            beginTo2D();
            transform(model, { (f32)pos.x, (f32)pos.y, 0 }, rot, scl);
            vtx v[4];
            float xy[4][2] = { {0, 0}, {1, 0}, {1, 1}, {0, 1} };
            for(int i = 0; i < 4; ++i)
            {
                v[i] = colorOf(clr);
                v[i].x = xy[i][0];
                v[i].y = xy[i][1];
                v[i].u = xy[i][0] * uv.x;
                v[i].v = xy[i][1] * uv.y;
            }
            submit(batch::quads, v, 4, (VkImageView)(uintptr_t)tex->getIdentifier()->getHardwareLink());
            endFrom2D();
            ObjectRenderEnd();
        }

        void vk_driver::drawTextureScale(texture *tex, const math::vec3f pos, const math::vec3f rot, const math::vec3f scl, const math::vec2f uv, const math::pixel clr) const noexcept
        {
            if(!tex || !tex->getIdentifier()) return;
            ObjectRenderBegin();
            transform(model, pos, rot, scl);
            vtx v[4];
            float xy[4][2] = { {-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f} };
            float st[4][2] = { {0, uv.y}, {uv.x, uv.y}, {uv.x, 0}, {0, 0} };
            for(int i = 0; i < 4; ++i)
            {
                v[i] = colorOf(clr);
                v[i].x = xy[i][0];
                v[i].y = xy[i][1];
                v[i].u = st[i][0];
                v[i].v = st[i][1];
            }
            submit(batch::quads, v, 4, (VkImageView)(uintptr_t)tex->getIdentifier()->getHardwareLink());
            ObjectRenderEnd();
        }

        void vk_driver::drawTextureCenter(texture *tex, const math::vec2i pos, const math::vec3f rot, const math::vec2f uv, const math::pixel clr) const noexcept
        {
            if(!tex || !tex->getIdentifier()) return;
            ObjectRenderBegin();
            beginTo2D();
            transform(model, { (f32)pos.x, (f32)pos.y, 0 }, rot, { (f32)tex->getDimension().x, (f32)tex->getDimension().y, 1 });
            vtx v[4];
            float xy[4][2] = { {-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f} };
            float st[4][2] = { {0, uv.y}, {uv.x, uv.y}, {uv.x, 0}, {0, 0} };
            for(int i = 0; i < 4; ++i)
            {
                v[i] = colorOf(clr);
                v[i].x = xy[i][0];
                v[i].y = xy[i][1];
                v[i].u = st[i][0];
                v[i].v = st[i][1];
            }
            submit(batch::quads, v, 4, (VkImageView)(uintptr_t)tex->getIdentifier()->getHardwareLink());
            endFrom2D();
            ObjectRenderEnd();
        }

        void vk_driver::drawTextureCenter(texture *tex, const math::vec3f pos, const math::vec3f rot, const math::vec2f uv, const math::pixel clr) const noexcept
        {
            if(!tex || !tex->getIdentifier()) return;
            ObjectRenderBegin();
            transform(model, pos, rot, { (f32)tex->getDimension().x, (f32)tex->getDimension().y, 1 });
            vtx v[4];
            float xy[4][2] = { {-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f} };
            float st[4][2] = { {0, uv.y}, {uv.x, uv.y}, {uv.x, 0}, {0, 0} };
            for(int i = 0; i < 4; ++i)
            {
                v[i] = colorOf(clr);
                v[i].x = xy[i][0];
                v[i].y = xy[i][1];
                v[i].u = st[i][0];
                v[i].v = st[i][1];
            }
            submit(batch::quads, v, 4, (VkImageView)(uintptr_t)tex->getIdentifier()->getHardwareLink());
            ObjectRenderEnd();
        }

        void vk_driver::drawMesh(mesh *m, const math::vec3f, const math::vec3f) const noexcept
        {
            if(!m || !mat)
                return;

            if(mat->effect)
            {
                ObjectRenderBegin();
                auto *vk = static_cast<vk_context*>(ctx.get());
                auto *sh = static_cast<vk_shader*>(mat->effect.get());
                if(sh && vk->isRecording() && vk->isInsidePass())
                {
                    u32 cull = vk->is2D() ? rfc_off : mat->fac;
                    if(sh->ensurePipeline(cull))
                    {
                        auto *vao = dynamic_cast<vk_vao*>(m->getIdentifier().get());
                        if(vao && vao->getVertexBuffer() && vao->getIndexCount())
                        {
                            sh->uploadUniforms();
                            VkCommandBuffer cmd = vk->getCommandBuffer();
                            VkExtent2D ext = vk->getActiveExtent();
                            VkViewport view = { 0, 0, (float)ext.width, (float)ext.height, 0.f, 1.f };
                            VkRect2D scissor = { {0, 0}, ext };
                            vkCmdSetViewport(cmd, 0, 1, &view);
                            vkCmdSetScissor(cmd, 0, 1, &scissor);
                            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, sh->getPipeline());
                            VkDescriptorSet set = sh->getDescriptorSet();
                            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, sh->getLayout(), 0, 1, &set, 0, nullptr);
                            VkBuffer bufs[3] = { vao->getVertexBuffer(), sh->getDummyBuffer(), sh->getDummyBuffer() };
                            VkDeviceSize offs[3] = { 0, 0, 0 };
                            if(vao->getExtraCount() > 0 && vao->getExtraBuffer(0))
                                bufs[1] = vao->getExtraBuffer(0);
                            if(vao->getExtraCount() > 1 && vao->getExtraBuffer(1))
                                bufs[2] = vao->getExtraBuffer(1);
                            vkCmdBindVertexBuffers(cmd, 0, 3, bufs, offs);
                            vkCmdBindIndexBuffer(cmd, vao->getIndexBuffer(), 0, VK_INDEX_TYPE_UINT32);
                            vkCmdDrawIndexed(cmd, vao->getIndexCount(), 1, 0, 0, 0);
                            bound_pipe = VK_NULL_HANDLE;
                            bound_set = VK_NULL_HANDLE;
                        }
                    }
                }
                ObjectRenderEnd();
                return;
            }

            ObjectRenderBegin();
            VkImageView view = VK_NULL_HANDLE;
            if(!mat->Texture.empty() && mat->Texture[0])
                view = (VkImageView)(uintptr_t)mat->Texture[0]->getHardwareLink();
            std::vector<vtx> v;
            if(m->indices.size())
            {
                v.reserve(m->indices.size() * 3);
                for(auto &tri : m->indices)
                {
                    for(int k = 0; k < 3; ++k)
                    {
                        auto &srcv = m->vertices[tri.vertex[k]];
                        vtx o = colorOf(srcv.Color);
                        o.x = srcv.Pos.x;
                        o.y = srcv.Pos.y;
                        o.z = srcv.Pos.z;
                        o.u = srcv.Coord.x;
                        o.v = srcv.Coord.y;
                        v.push_back(o);
                    }
                }
                submit(batch::triangles, v.data(), (u32)v.size(), view);
            }
            else if(m->vertices.size())
            {
                v.resize(m->vertices.size());
                for(u32 i = 0; i < m->vertices.size(); ++i)
                {
                    v[i] = colorOf(m->vertices[i].Color);
                    v[i].x = m->vertices[i].Pos.x;
                    v[i].y = m->vertices[i].Pos.y;
                    v[i].z = m->vertices[i].Pos.z;
                    v[i].u = m->vertices[i].Coord.x;
                    v[i].v = m->vertices[i].Coord.y;
                }
                batch kind = batch::triangles;
                if(mat->mode == rmd_point) kind = batch::points;
                else if(mat->mode == rmd_line) kind = batch::lines;
                else if(mat->mode == rmd_line_loop) kind = batch::line_strip;
                submit(kind, v.data(), (u32)v.size(), view);
            }
            ObjectRenderEnd();
        }

        void vk_driver::setActiveMaterial(std::shared_ptr<material> i) noexcept
        {
            if(mat && mat->effect)
                mat->effect->unbind();
            if(i && i->effect)
                i->effect->bind();
            mat = i;
        }

        std::shared_ptr<material> vk_driver::getActiveMaterial() const noexcept
        {
            return mat;
        }
    }
}
