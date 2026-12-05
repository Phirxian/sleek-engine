#ifndef VK_PIPELINE_CACHE
#define VK_PIPELINE_CACHE

#include "vk.h"

#include <cstdint>
#include <vector>

namespace sleek
{
    namespace driver
    {
        struct vk_pipeline_desc
        {
            enum class vertex_layout : uint8_t
            {
                builtin,
                mesh
            };

            VkShaderModule vert = VK_NULL_HANDLE;
            VkShaderModule frag = VK_NULL_HANDLE;
            const char *vert_entry = "main";
            const char *frag_entry = "main";
            VkPipelineLayout layout = VK_NULL_HANDLE;
            VkRenderPass pass = VK_NULL_HANDLE;
            uint32_t colors = 1;
            VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            VkCullModeFlags cull = VK_CULL_MODE_NONE;
            VkCompareOp depth_compare = VK_COMPARE_OP_LESS_OR_EQUAL;
            vertex_layout verts = vertex_layout::builtin;
            bool depth = false;
            bool alpha_blend = false;
            bool dynamic_line_width = false;
        };

        class vk_pipeline_cache
        {
            public:
                explicit vk_pipeline_cache(VkDevice device) noexcept;
                ~vk_pipeline_cache() noexcept;

                vk_pipeline_cache(const vk_pipeline_cache&) = delete;
                vk_pipeline_cache &operator=(const vk_pipeline_cache&) = delete;

                VkPipeline acquire(const vk_pipeline_desc &desc) noexcept;
                void drop_module(VkShaderModule module) noexcept;
                void clear() noexcept;

            private:
                struct entry
                {
                    vk_pipeline_desc key;
                    VkPipeline pipe = VK_NULL_HANDLE;
                };

                static bool same(const vk_pipeline_desc &a, const vk_pipeline_desc &b) noexcept;
                static bool same_entry(const char *a, const char *b) noexcept;
                VkPipeline create(const vk_pipeline_desc &desc) noexcept;

                VkDevice device;
                std::vector<entry> entries;
                size_t mru;
        };
    }
}

#endif
