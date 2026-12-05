#include "vk_shader.h"
#include "vk_context.h"

#include "vk_texture.h"
#include "vk_texture_fbo.h"
#include "../../math/vertex.h"

#include <shaderc/shaderc.h>

#include <cstddef>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>

namespace sleek
{
    namespace driver
    {
        static bool is_spirv(const std::string &src)
        {
            if(src.size() < 20 || (src.size() % 4) != 0)
                return false;
            uint32_t magic = 0;
            std::memcpy(&magic, src.data(), sizeof(magic));
            return magic == 0x07230203;
        }

        vk_shader::vk_shader(const vk_context *c) noexcept
            : cx(c), pipeline(VK_NULL_HANDLE), layout(VK_NULL_HANDLE), compute(VK_NULL_HANDLE),
              ubo(VK_NULL_HANDLE), ubo_memory(VK_NULL_HANDLE), set_layout(VK_NULL_HANDLE), pool(VK_NULL_HANDLE), set(VK_NULL_HANDLE),
              sampler(VK_NULL_HANDLE), white_image(VK_NULL_HANDLE), white_view(VK_NULL_HANDLE), white_memory(VK_NULL_HANDLE),
              dummy(VK_NULL_HANDLE), dummy_memory(VK_NULL_HANDLE), piped_pass(VK_NULL_HANDLE), piped_colors(0), piped_cull(0), piped_depth(false), bound(false)
        {
            for(int i = 0; i < shd_count; ++i)
                modules[i] = VK_NULL_HANDLE;
        }

        vk_shader::~vk_shader() noexcept
        {
            destroyModules();
        }

        void vk_shader::destroyModules() noexcept
        {
            if(!cx || !cx->getDevice())
                return;
            VkDevice device = cx->getDevice();
            if(pipeline) vkDestroyPipeline(device, pipeline, nullptr);
            if(compute) vkDestroyPipeline(device, compute, nullptr);
            if(layout) vkDestroyPipelineLayout(device, layout, nullptr);
            if(set_layout) vkDestroyDescriptorSetLayout(device, set_layout, nullptr);
            if(pool) vkDestroyDescriptorPool(device, pool, nullptr);
            if(sampler) vkDestroySampler(device, sampler, nullptr);
            if(white_view) vkDestroyImageView(device, white_view, nullptr);
            if(white_image) vkDestroyImage(device, white_image, nullptr);
            if(white_memory) vkFreeMemory(device, white_memory, nullptr);
            if(ubo) vkDestroyBuffer(device, ubo, nullptr);
            if(ubo_memory) vkFreeMemory(device, ubo_memory, nullptr);
            if(dummy) vkDestroyBuffer(device, dummy, nullptr);
            if(dummy_memory) vkFreeMemory(device, dummy_memory, nullptr);
            layout = VK_NULL_HANDLE;
            set_layout = VK_NULL_HANDLE;
            pool = VK_NULL_HANDLE;
            set = VK_NULL_HANDLE;
            sampler = VK_NULL_HANDLE;
            white_image = VK_NULL_HANDLE;
            white_view = VK_NULL_HANDLE;
            white_memory = VK_NULL_HANDLE;
            ubo = dummy = VK_NULL_HANDLE;
            ubo_memory = dummy_memory = VK_NULL_HANDLE;
            pipeline = compute = VK_NULL_HANDLE;
            piped_pass = VK_NULL_HANDLE;
            for(int i = 0; i < shd_count; ++i)
            {
                if(modules[i])
                    vkDestroyShaderModule(device, modules[i], nullptr);
                modules[i] = VK_NULL_HANDLE;
            }
        }

        void vk_shader::attacheShader(const shader_type stage, const std::string &prog, const std::string &main) noexcept
        {
            if(stage <= 0 || stage >= shd_count)
                return;
            source[stage] = prog;
            entry[stage] = main.empty() ? "main" : main;
        }

        void vk_shader::detacheShader(const shader_type stage) noexcept
        {
            if(stage <= 0 || stage >= shd_count)
                return;
            source[stage].clear();
            entry[stage].clear();
            if(cx && cx->getDevice() && modules[stage])
            {
                vkDestroyShaderModule(cx->getDevice(), modules[stage], nullptr);
                modules[stage] = VK_NULL_HANDLE;
            }
        }

        bool vk_shader::compileShader() noexcept
        {
            if(!cx || !cx->getDevice())
                return false;
            destroyModules();

            bool any = false;
            for(int i = 1; i < shd_count; ++i)
            {
                if(source[i].empty())
                    continue;
                std::vector<uint32_t> compiled;
                const uint32_t *code = reinterpret_cast<const uint32_t*>(source[i].data());
                size_t code_bytes = source[i].size();
                if(!is_spirv(source[i]))
                {
                    static const shaderc_shader_kind kinds[] = {
                        shaderc_glsl_infer_from_source,
                        shaderc_glsl_fragment_shader,
                        shaderc_glsl_vertex_shader,
                        shaderc_glsl_geometry_shader,
                        shaderc_glsl_tess_control_shader,
                        shaderc_glsl_tess_evaluation_shader,
                        shaderc_glsl_compute_shader
                    };
                    shaderc_compiler_t compiler = shaderc_compiler_initialize();
                    shaderc_compile_options_t options = shaderc_compile_options_initialize();
                    shaderc_compile_options_set_target_env(options, shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_0);
                    std::string glsl = source[i];
                    auto ver = glsl.find("#version 430");
                    if(ver != std::string::npos)
                        glsl.replace(ver, std::strlen("#version 430"), "#version 450");
                    const char *entry_name = entry[i].empty() ? "main" : entry[i].c_str();
                    shaderc_compilation_result_t result = shaderc_compile_into_spv(
                        compiler, glsl.data(), glsl.size(), kinds[i], shader_type_name[i], entry_name, options);
                    if(shaderc_result_get_compilation_status(result) != shaderc_compilation_status_success)
                    {
                        printf("vulkan shader: %s\n", shaderc_result_get_error_message(result));
                        shaderc_result_release(result);
                        shaderc_compile_options_release(options);
                        shaderc_compiler_release(compiler);
                        continue;
                    }
                    code_bytes = shaderc_result_get_length(result);
                    compiled.resize(code_bytes / sizeof(uint32_t));
                    std::memcpy(compiled.data(), shaderc_result_get_bytes(result), code_bytes);
                    code = compiled.data();
                    shaderc_result_release(result);
                    shaderc_compile_options_release(options);
                    shaderc_compiler_release(compiler);
                }
                VkShaderModuleCreateInfo mi = {};
                mi.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
                mi.codeSize = code_bytes;
                mi.pCode = code;
                if(vkCreateShaderModule(cx->getDevice(), &mi, nullptr, &modules[i]) != VK_SUCCESS)
                    return false;
                any = true;
            }
            if(!any)
                return false;
            compiled = 1;
            return true;
        }

        void vk_shader::write(const std::string &name, const void *data, u32 bytes) noexcept
        {
            auto &slot = values[name];
            slot.resize(bytes);
            std::memcpy(slot.data(), data, bytes);
        }

        void vk_shader::setVariable(const std::string &name, const f32 v) noexcept { write(name, &v, sizeof(v)); }
        void vk_shader::setVariable(const std::string &name, const s32 v) noexcept { write(name, &v, sizeof(v)); }
        void vk_shader::setVariable(const std::string &name, const u32 v) noexcept { write(name, &v, sizeof(v)); }
        void vk_shader::setVariable(const std::string &name, const math::vec2f &v) noexcept { write(name, &v, sizeof(v)); }
        void vk_shader::setVariable(const std::string &name, const math::vec3f &v) noexcept { write(name, &v, sizeof(v)); }
        void vk_shader::setVariable(const std::string &name, const math::vec4f &v) noexcept { write(name, &v, sizeof(v)); }
        void vk_shader::setVariable(const std::string &name, const math::quatf &v) noexcept { write(name, &v, sizeof(v)); }
        void vk_shader::setVariable(const std::string &name, const math::mat4f &v) noexcept { write(name, &v, sizeof(v)); }

        void vk_shader::setVariable(const std::string &name, int count, const f32 *v) noexcept { write(name, v, sizeof(f32) * count); }
        void vk_shader::setVariable(const std::string &name, int count, const s32 *v) noexcept { write(name, v, sizeof(s32) * count); }
        void vk_shader::setVariable(const std::string &name, int count, const u32 *v) noexcept { write(name, v, sizeof(u32) * count); }
        void vk_shader::setVariable(const std::string &name, int count, const math::vec2f *v) noexcept { write(name, v, sizeof(math::vec2f) * count); }
        void vk_shader::setVariable(const std::string &name, int count, const math::vec3f *v) noexcept { write(name, v, sizeof(math::vec3f) * count); }
        void vk_shader::setVariable(const std::string &name, int count, const math::vec4f *v) noexcept { write(name, v, sizeof(math::vec4f) * count); }
        void vk_shader::setVariable(const std::string &name, int count, const math::quatf *v) noexcept { write(name, v, sizeof(math::quatf) * count); }
        void vk_shader::setVariable(const std::string &name, int count, const math::mat4f *v) noexcept { write(name, v, sizeof(math::mat4f) * count); }

        void vk_shader::setTexture(const std::string &name, identifier *tex, const s32) noexcept
        {
            textures[name] = tex;
        }

        u32 vk_shader::getVariableID(const std::string &name) const noexcept
        {
            u32 id = 0;
            for(auto &slot : values)
            {
                if(slot.first == name)
                    return id;
                id++;
            }
            return 0;
        }

        void vk_shader::dispatch(const math::vec3i &groups) noexcept
        {
            if(!compute || !cx || !cx->isRecording() || cx->isInsidePass())
                return;
            vkCmdBindPipeline(cx->getCommandBuffer(), VK_PIPELINE_BIND_POINT_COMPUTE, compute);
            vkCmdDispatch(cx->getCommandBuffer(), (uint32_t)groups.x, (uint32_t)groups.y, (uint32_t)groups.z);
        }

        static uint32_t mem_index(VkPhysicalDevice gpu, uint32_t bits, VkMemoryPropertyFlags flags)
        {
            VkPhysicalDeviceMemoryProperties props;
            vkGetPhysicalDeviceMemoryProperties(gpu, &props);
            for(uint32_t i = 0; i < props.memoryTypeCount; ++i)
                if((bits & (1u << i)) && (props.memoryTypes[i].propertyFlags & flags) == flags)
                    return i;
            return ~0u;
        }

        bool vk_shader::ensureResources() noexcept
        {
            if(set)
                return true;
            if(!cx || !cx->getDevice())
                return false;
            VkDevice device = cx->getDevice();

            VkDescriptorSetLayoutBinding binds[6] = {};
            binds[0].binding = 0;
            binds[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            binds[0].descriptorCount = 1;
            binds[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
            for(int i = 1; i < 6; ++i)
            {
                binds[i].binding = i;
                binds[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                binds[i].descriptorCount = 1;
                binds[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
            }
            VkDescriptorSetLayoutCreateInfo sl = {};
            sl.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
            sl.bindingCount = 6;
            sl.pBindings = binds;
            if(vkCreateDescriptorSetLayout(device, &sl, nullptr, &set_layout) != VK_SUCCESS)
                return false;

            VkDescriptorPoolSize sizes[2] = {
                { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1 },
                { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 5 }
            };
            VkDescriptorPoolCreateInfo pi = {};
            pi.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
            pi.maxSets = 1;
            pi.poolSizeCount = 2;
            pi.pPoolSizes = sizes;
            if(vkCreateDescriptorPool(device, &pi, nullptr, &pool) != VK_SUCCESS)
                return false;
            VkDescriptorSetAllocateInfo ai = {};
            ai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
            ai.descriptorPool = pool;
            ai.descriptorSetCount = 1;
            ai.pSetLayouts = &set_layout;
            if(vkAllocateDescriptorSets(device, &ai, &set) != VK_SUCCESS)
                return false;

            VkBufferCreateInfo bi = {};
            bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
            bi.size = 8192;
            bi.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
            if(vkCreateBuffer(device, &bi, nullptr, &ubo) != VK_SUCCESS)
                return false;
            VkMemoryRequirements req;
            vkGetBufferMemoryRequirements(device, ubo, &req);
            VkMemoryAllocateInfo mai = {};
            mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            mai.allocationSize = req.size;
            mai.memoryTypeIndex = mem_index(cx->getGpu(), req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            if(mai.memoryTypeIndex == ~0u || vkAllocateMemory(device, &mai, nullptr, &ubo_memory) != VK_SUCCESS)
                return false;
            vkBindBufferMemory(device, ubo, ubo_memory, 0);

            bi.size = 1024 * 1024;
            bi.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
            if(vkCreateBuffer(device, &bi, nullptr, &dummy) != VK_SUCCESS)
                return false;
            vkGetBufferMemoryRequirements(device, dummy, &req);
            mai.allocationSize = req.size;
            mai.memoryTypeIndex = mem_index(cx->getGpu(), req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            if(mai.memoryTypeIndex == ~0u || vkAllocateMemory(device, &mai, nullptr, &dummy_memory) != VK_SUCCESS)
                return false;
            vkBindBufferMemory(device, dummy, dummy_memory, 0);
            void *zeros = nullptr;
            vkMapMemory(device, dummy_memory, 0, 1024 * 1024, 0, &zeros);
            std::memset(zeros, 0, 1024 * 1024);
            vkUnmapMemory(device, dummy_memory);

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
            ii.extent = {1, 1, 1};
            ii.mipLevels = 1;
            ii.arrayLayers = 1;
            ii.samples = VK_SAMPLE_COUNT_1_BIT;
            ii.tiling = VK_IMAGE_TILING_OPTIMAL;
            ii.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
            ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            if(vkCreateImage(device, &ii, nullptr, &white_image) != VK_SUCCESS)
                return false;
            vkGetImageMemoryRequirements(device, white_image, &req);
            mai.allocationSize = req.size;
            mai.memoryTypeIndex = mem_index(cx->getGpu(), req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
            if(mai.memoryTypeIndex == ~0u || vkAllocateMemory(device, &mai, nullptr, &white_memory) != VK_SUCCESS)
                return false;
            vkBindImageMemory(device, white_image, white_memory, 0);
            VkImageViewCreateInfo vi = {};
            vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            vi.image = white_image;
            vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
            vi.format = VK_FORMAT_R8G8B8A8_UNORM;
            vi.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            vi.subresourceRange.levelCount = 1;
            vi.subresourceRange.layerCount = 1;
            if(vkCreateImageView(device, &vi, nullptr, &white_view) != VK_SUCCESS)
                return false;

            VkBuffer staging = VK_NULL_HANDLE;
            VkDeviceMemory staging_mem = VK_NULL_HANDLE;
            bi.size = 4;
            bi.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
            vkCreateBuffer(device, &bi, nullptr, &staging);
            vkGetBufferMemoryRequirements(device, staging, &req);
            mai.allocationSize = req.size;
            mai.memoryTypeIndex = mem_index(cx->getGpu(), req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            vkAllocateMemory(device, &mai, nullptr, &staging_mem);
            vkBindBufferMemory(device, staging, staging_mem, 0);
            void *mapped = nullptr;
            vkMapMemory(device, staging_mem, 0, 4, 0, &mapped);
            u8 px[4] = {255, 255, 255, 255};
            std::memcpy(mapped, px, 4);
            vkUnmapMemory(device, staging_mem);

            VkCommandPool upool = VK_NULL_HANDLE;
            VkCommandPoolCreateInfo pci = {};
            pci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
            pci.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
            pci.queueFamilyIndex = cx->getQueueFamily();
            vkCreateCommandPool(device, &pci, nullptr, &upool);
            VkCommandBuffer upload = VK_NULL_HANDLE;
            VkCommandBufferAllocateInfo cai = {};
            cai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
            cai.commandPool = upool;
            cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            cai.commandBufferCount = 1;
            vkAllocateCommandBuffers(device, &cai, &upload);
            VkCommandBufferBeginInfo ubi = {};
            ubi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            ubi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
            vkBeginCommandBuffer(upload, &ubi);
            VkImageMemoryBarrier bar = {};
            bar.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
            bar.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            bar.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            bar.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            bar.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            bar.image = white_image;
            bar.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            bar.subresourceRange.levelCount = 1;
            bar.subresourceRange.layerCount = 1;
            bar.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            vkCmdPipelineBarrier(upload, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &bar);
            VkBufferImageCopy copy = {};
            copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            copy.imageSubresource.layerCount = 1;
            copy.imageExtent = {1, 1, 1};
            vkCmdCopyBufferToImage(upload, staging, white_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
            bar.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            bar.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            bar.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            bar.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            vkCmdPipelineBarrier(upload, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &bar);
            vkEndCommandBuffer(upload);
            VkSubmitInfo submit = {};
            submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
            submit.commandBufferCount = 1;
            submit.pCommandBuffers = &upload;
            vkQueueSubmit(cx->getQueue(), 1, &submit, VK_NULL_HANDLE);
            vkQueueWaitIdle(cx->getQueue());
            vkDestroyBuffer(device, staging, nullptr);
            vkFreeMemory(device, staging_mem, nullptr);
            vkDestroyCommandPool(device, upool, nullptr);

            VkPipelineLayoutCreateInfo li = {};
            li.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
            li.setLayoutCount = 1;
            li.pSetLayouts = &set_layout;
            return vkCreatePipelineLayout(device, &li, nullptr, &layout) == VK_SUCCESS;
        }

        bool vk_shader::ensurePipeline(u32 cull) noexcept
        {
            if(!modules[shd_vert] || !modules[shd_frag] || !cx || !cx->getActivePass())
                return false;
            if(!ensureResources())
                return false;
            VkRenderPass pass = cx->getActivePass();
            uint32_t colors = cx->getActiveColors();
            bool depth = cx->getActiveDepth();
            if(pipeline && piped_pass == pass && piped_colors == colors && piped_depth == depth && piped_cull == cull)
                return true;
            if(pipeline)
                vkDestroyPipeline(cx->getDevice(), pipeline, nullptr);
            pipeline = VK_NULL_HANDLE;

            VkVertexInputBindingDescription vb[3] = {};
            vb[0].binding = 0;
            vb[0].stride = sizeof(math::vertex);
            vb[0].inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
            vb[1].binding = 1;
            vb[1].stride = sizeof(math::vec4f);
            vb[1].inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
            vb[2].binding = 2;
            vb[2].stride = sizeof(math::vec4c);
            vb[2].inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

            VkVertexInputAttributeDescription at[6] = {};
            at[0] = { 0, 0, VK_FORMAT_R32G32B32_SFLOAT, (uint32_t)offsetof(math::vertex, Pos) };
            at[1] = { 1, 0, VK_FORMAT_R32G32B32_SFLOAT, (uint32_t)offsetof(math::vertex, Normal) };
            at[2] = { 2, 0, VK_FORMAT_R32G32_SFLOAT, (uint32_t)offsetof(math::vertex, Coord) };
            at[3] = { 3, 0, VK_FORMAT_R8G8B8A8_UNORM, (uint32_t)offsetof(math::vertex, Color) };
            at[4] = { 4, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 0 };
            at[5] = { 5, 2, VK_FORMAT_R8G8B8A8_UINT, 0 };

            VkPipelineVertexInputStateCreateInfo vi = {};
            vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
            vi.vertexBindingDescriptionCount = 3;
            vi.pVertexBindingDescriptions = vb;
            vi.vertexAttributeDescriptionCount = 6;
            vi.pVertexAttributeDescriptions = at;

            VkPipelineShaderStageCreateInfo stages[2] = {};
            stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
            stages[0].module = modules[shd_vert];
            stages[0].pName = entry[shd_vert].empty() ? "main" : entry[shd_vert].c_str();
            stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
            stages[1].module = modules[shd_frag];
            stages[1].pName = entry[shd_frag].empty() ? "main" : entry[shd_frag].c_str();

            VkPipelineInputAssemblyStateCreateInfo ia = {};
            ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            VkPipelineViewportStateCreateInfo vp = {};
            vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
            vp.viewportCount = 1;
            vp.scissorCount = 1;
            VkPipelineRasterizationStateCreateInfo rs = {};
            rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            rs.polygonMode = VK_POLYGON_MODE_FILL;
            static const VkCullModeFlags cull_mode[] = {
                VK_CULL_MODE_NONE,
                VK_CULL_MODE_BACK_BIT,
                VK_CULL_MODE_FRONT_BIT,
                VK_CULL_MODE_NONE,
                VK_CULL_MODE_FRONT_AND_BACK
            };
            rs.cullMode = cull < 5 ? cull_mode[cull] : VK_CULL_MODE_NONE;
            rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
            rs.lineWidth = 1.f;
            VkPipelineMultisampleStateCreateInfo ms = {};
            ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
            ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
            VkPipelineDepthStencilStateCreateInfo ds = {};
            ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
            ds.depthTestEnable = depth ? VK_TRUE : VK_FALSE;
            ds.depthWriteEnable = depth ? VK_TRUE : VK_FALSE;
            ds.depthCompareOp = VK_COMPARE_OP_LESS;
            std::vector<VkPipelineColorBlendAttachmentState> blends(colors ? colors : 1);
            for(auto &b : blends)
                b.colorWriteMask = 0xf;
            VkPipelineColorBlendStateCreateInfo cb = {};
            cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            cb.attachmentCount = (uint32_t)blends.size();
            cb.pAttachments = blends.data();
            VkDynamicState dyn[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
            VkPipelineDynamicStateCreateInfo dy = {};
            dy.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
            dy.dynamicStateCount = 2;
            dy.pDynamicStates = dyn;

            VkGraphicsPipelineCreateInfo gp = {};
            gp.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
            gp.stageCount = 2;
            gp.pStages = stages;
            gp.pVertexInputState = &vi;
            gp.pInputAssemblyState = &ia;
            gp.pViewportState = &vp;
            gp.pRasterizationState = &rs;
            gp.pMultisampleState = &ms;
            gp.pDepthStencilState = &ds;
            gp.pColorBlendState = &cb;
            gp.pDynamicState = &dy;
            gp.layout = layout;
            gp.renderPass = pass;
            if(vkCreateGraphicsPipelines(cx->getDevice(), VK_NULL_HANDLE, 1, &gp, nullptr, &pipeline) != VK_SUCCESS)
                return false;
            piped_pass = pass;
            piped_colors = colors;
            piped_cull = cull;
            piped_depth = depth;
            return true;
        }

        void vk_shader::uploadUniforms() noexcept
        {
            if(!ensureResources())
                return;
            u8 block[8192];
            std::memset(block, 0, sizeof(block));
            auto scatter = [&](int dst, const std::vector<u8> &src, int tight, int stride)
            {
                if(dst < 0 || tight <= 0)
                    return;
                int n = (int)src.size() / tight;
                for(int i = 0; i < n; ++i)
                {
                    int at = dst + i * stride;
                    if(at < 0 || at + tight > (int)sizeof(block))
                        break;
                    std::memcpy(block + at, src.data() + i * tight, tight);
                }
            };
            for(auto &slot : values)
            {
                const std::string &name = slot.first;
                const auto &src = slot.second;
                if(name == "model") scatter(0, src, 64, 64);
                else if(name == "view") scatter(64, src, 64, 64);
                else if(name == "projection") scatter(128, src, 64, 64);
                else if(name == "bones") scatter(192, src, 64, 64);
                else if(name == "offset") scatter(2240, src, 64, 64);
                else if(name == "handle") scatter(2320, src, 12, 16);
                else if(name == "position" && src.size() > 16) scatter(2832, src, 12, 16);
                else if(name == "rotation") scatter(3344, src, 16, 16);
                else if(name == "scale") scatter(3856, src, 12, 16);
                else if(name == "resolution") scatter(0, src, (int)src.size(), (int)src.size());
                else if(name == "znear") scatter(8, src, 4, 4);
                else if(name == "zfar") scatter(12, src, 4, 4);
                else if(name == "steep") scatter(16, src, 4, 4);
                else if(name == "time") scatter(20, src, 4, 4);
            }
            void *mapped = nullptr;
            vkMapMemory(cx->getDevice(), ubo_memory, 0, sizeof(block), 0, &mapped);
            std::memcpy(mapped, block, sizeof(block));
            vkUnmapMemory(cx->getDevice(), ubo_memory);

            VkDescriptorBufferInfo ubo_info = { ubo, 0, sizeof(block) };
            VkImageView views[5] = { white_view, white_view, white_view, white_view, white_view };
            auto take = [&](const char *name, int slot)
            {
                auto it = textures.find(name);
                if(it == textures.end() || !it->second)
                    return;
                views[slot] = (VkImageView)(uintptr_t)it->second->getHardwareLink();
            };
            take("base", 0);
            take("splat0", 0);
            take("splat1", 1);
            take("splat2", 2);
            take("sandTex", 3);
            take("groundTex", 4);
            take("dirtTex", 5);
            take("mossTex", 6);
            take("snowTex", 7);
            take("rockTex", 8);
            take("sandState", 0);
            take("normal", 1);
            take("position", 2);
            take("last", 3);
            take("redux", 4);

            VkWriteDescriptorSet writes[6] = {};
            writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[0].dstSet = set;
            writes[0].dstBinding = 0;
            writes[0].descriptorCount = 1;
            writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            writes[0].pBufferInfo = &ubo_info;
            VkDescriptorImageInfo images[5];
            for(int i = 0; i < 5; ++i)
            {
                images[i].sampler = sampler;
                images[i].imageView = views[i];
                images[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                writes[i + 1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                writes[i + 1].dstSet = set;
                writes[i + 1].dstBinding = i + 1;
                writes[i + 1].descriptorCount = 1;
                writes[i + 1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                writes[i + 1].pImageInfo = &images[i];
            }
            vkUpdateDescriptorSets(cx->getDevice(), 6, writes, 0, nullptr);
        }

        bool vk_shader::uniform(const std::string &name, math::mat4f &out) const noexcept
        {
            auto it = values.find(name);
            if(it == values.end() || it->second.size() < sizeof(out))
                return false;
            std::memcpy(&out, it->second.data(), sizeof(out));
            return true;
        }

        void vk_shader::bind() noexcept
        {
            bound = true;
        }

        void vk_shader::unbind() noexcept
        {
            bound = false;
        }
    }
}
