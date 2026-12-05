#ifndef VK_SHADER
#define VK_SHADER

#include "vk.h"
#include "../shader.h"

#include <map>
#include <vector>

namespace sleek
{
    namespace driver
    {
        class vk_context;
        class mesh;
        class material;

        class vk_shader : public shader
        {
            public:
                explicit vk_shader(const vk_context*) noexcept;
                virtual ~vk_shader() noexcept;

                virtual void* getHardwareTarget() const noexcept { return (void*)(uintptr_t)modules[shd_vert]; }
                virtual void* getHardwareLink() const noexcept { return (void*)(uintptr_t)pipeline; }

                virtual bool compileShader() noexcept;
                virtual void attacheShader(const shader_type, const std::string &prog, const std::string &main) noexcept;
                virtual void detacheShader(const shader_type) noexcept;

                virtual void setVariable(const std::string&, const f32) noexcept;
                virtual void setVariable(const std::string&, const s32) noexcept;
                virtual void setVariable(const std::string&, const u32) noexcept;
                virtual void setVariable(const std::string&, const math::vec2f&) noexcept;
                virtual void setVariable(const std::string&, const math::vec3f&) noexcept;
                virtual void setVariable(const std::string&, const math::vec4f&) noexcept;
                virtual void setVariable(const std::string&, const math::quatf&) noexcept;
                virtual void setTexture(const std::string&, identifier*, const s32) noexcept;

                virtual void setVariable(const std::string&, int count, const f32*) noexcept;
                virtual void setVariable(const std::string&, int count, const s32*) noexcept;
                virtual void setVariable(const std::string&, int count, const u32*) noexcept;
                virtual void setVariable(const std::string&, int count, const math::vec2f*) noexcept;
                virtual void setVariable(const std::string&, int count, const math::vec3f*) noexcept;
                virtual void setVariable(const std::string&, int count, const math::vec4f*) noexcept;
                virtual void setVariable(const std::string&, int count, const math::quatf*) noexcept;

                virtual void setVariable(const std::string&, const math::mat4f&) noexcept;
                virtual void setVariable(const std::string&, int count, const math::mat4f*) noexcept;

                virtual u32 getVariableID(const std::string&) const noexcept;

                virtual void dispatch(const math::vec3i&) noexcept;

                virtual void bind() noexcept;
                virtual void unbind() noexcept;
                bool uniform(const std::string &name, math::mat4f &out) const noexcept;

                bool ensurePipeline(u32 cull) noexcept;
                void uploadUniforms() noexcept;
                VkPipeline getPipeline() const noexcept { return pipeline; }
                VkPipelineLayout getLayout() const noexcept { return layout; }
                VkDescriptorSet getDescriptorSet() const noexcept { return set; }
                VkBuffer getDummyBuffer() const noexcept { return dummy; }
            protected:
                void write(const std::string&, const void*, u32 bytes) noexcept;
                void destroyModules() noexcept;
                bool ensureResources() noexcept;

                const vk_context *cx;
                VkShaderModule modules[shd_count];
                std::string entry[shd_count];
                VkPipeline pipeline;
                VkPipelineLayout layout;
                VkPipeline compute;
                std::map<std::string, std::vector<u8>> values;
                std::map<std::string, identifier*> textures;
                VkBuffer ubo;
                VkDeviceMemory ubo_memory;
                VkDescriptorSetLayout set_layout;
                VkDescriptorPool pool;
                VkDescriptorSet set;
                VkSampler sampler;
                VkImage white_image;
                VkImageView white_view;
                VkDeviceMemory white_memory;
                VkBuffer dummy;
                VkDeviceMemory dummy_memory;
                VkRenderPass piped_pass;
                uint32_t piped_colors;
                u32 piped_cull;
                bool piped_depth;
                bool bound;
        };
    }
}

#endif
