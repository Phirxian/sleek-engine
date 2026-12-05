#include "vk_pipeline_cache.h"

#include "../../math/vertex.h"

#include <cstddef>
#include <cstring>
#include <vector>

namespace sleek
{
    namespace driver
    {
        vk_pipeline_cache::vk_pipeline_cache(VkDevice d) noexcept
            : device(d), mru(~(size_t)0)
        {
        }

        vk_pipeline_cache::~vk_pipeline_cache() noexcept
        {
            clear();
        }

        bool vk_pipeline_cache::same_entry(const char *a, const char *b) noexcept
        {
            if(a == b)
                return true;
            if(!a || !b)
                return false;
            return std::strcmp(a, b) == 0;
        }

        bool vk_pipeline_cache::same(const vk_pipeline_desc &a, const vk_pipeline_desc &b) noexcept
        {
            return a.vert == b.vert
                && a.frag == b.frag
                && a.layout == b.layout
                && a.pass == b.pass
                && a.colors == b.colors
                && a.depth == b.depth
                && a.topology == b.topology
                && a.cull == b.cull
                && a.depth_compare == b.depth_compare
                && a.alpha_blend == b.alpha_blend
                && a.dynamic_line_width == b.dynamic_line_width
                && a.verts == b.verts
                && same_entry(a.vert_entry, b.vert_entry)
                && same_entry(a.frag_entry, b.frag_entry);
        }

        VkPipeline vk_pipeline_cache::acquire(const vk_pipeline_desc &desc) noexcept
        {
            if(!device || !desc.vert || !desc.frag || !desc.layout || !desc.pass)
                return VK_NULL_HANDLE;

            if(mru < entries.size() && same(entries[mru].key, desc))
                return entries[mru].pipe;

            for(size_t i = 0; i < entries.size(); ++i)
            {
                if(same(entries[i].key, desc))
                {
                    mru = i;
                    return entries[i].pipe;
                }
            }

            VkPipeline pipe = create(desc);
            if(!pipe)
                return VK_NULL_HANDLE;

            entries.push_back({ desc, pipe });
            mru = entries.size() - 1;
            return pipe;
        }

        void vk_pipeline_cache::drop_module(VkShaderModule module) noexcept
        {
            if(!device || !module)
                return;

            for(size_t i = 0; i < entries.size();)
            {
                if(entries[i].key.vert == module || entries[i].key.frag == module)
                {
                    if(entries[i].pipe)
                        vkDestroyPipeline(device, entries[i].pipe, nullptr);
                    entries[i] = entries.back();
                    entries.pop_back();
                    mru = ~(size_t)0;
                }
                else
                    ++i;
            }
        }

        void vk_pipeline_cache::clear() noexcept
        {
            if(device)
            {
                for(auto &slot : entries)
                {
                    if(slot.pipe)
                        vkDestroyPipeline(device, slot.pipe, nullptr);
                }
            }
            entries.clear();
            mru = ~(size_t)0;
        }

        VkPipeline vk_pipeline_cache::create(const vk_pipeline_desc &desc) noexcept
        {
            const char *vert_name = desc.vert_entry ? desc.vert_entry : "main";
            const char *frag_name = desc.frag_entry ? desc.frag_entry : "main";

            VkPipelineShaderStageCreateInfo stages[2] = {};
            stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
            stages[0].module = desc.vert;
            stages[0].pName = vert_name;
            stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
            stages[1].module = desc.frag;
            stages[1].pName = frag_name;

            VkVertexInputBindingDescription binds[3] = {};
            VkVertexInputAttributeDescription attrs[6] = {};
            uint32_t bind_count = 0;
            uint32_t attr_count = 0;

            if(desc.verts == vk_pipeline_desc::vertex_layout::builtin)
            {
                binds[0].binding = 0;
                binds[0].stride = 48;
                binds[0].inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
                attrs[0] = { 0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0 };
                attrs[1] = { 1, 0, VK_FORMAT_R32G32_SFLOAT, 12 };
                attrs[2] = { 2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 32 };
                bind_count = 1;
                attr_count = 3;
            }
            else
            {
                binds[0].binding = 0;
                binds[0].stride = (uint32_t)sizeof(math::vertex);
                binds[0].inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
                binds[1].binding = 1;
                binds[1].stride = (uint32_t)sizeof(math::vec4f);
                binds[1].inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
                binds[2].binding = 2;
                binds[2].stride = (uint32_t)sizeof(math::vec4c);
                binds[2].inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
                attrs[0] = { 0, 0, VK_FORMAT_R32G32B32_SFLOAT, (uint32_t)offsetof(math::vertex, Pos) };
                attrs[1] = { 1, 0, VK_FORMAT_R32G32B32_SFLOAT, (uint32_t)offsetof(math::vertex, Normal) };
                attrs[2] = { 2, 0, VK_FORMAT_R32G32_SFLOAT, (uint32_t)offsetof(math::vertex, Coord) };
                attrs[3] = { 3, 0, VK_FORMAT_R8G8B8A8_UNORM, (uint32_t)offsetof(math::vertex, Color) };
                attrs[4] = { 4, 1, VK_FORMAT_R32G32B32A32_SFLOAT, 0 };
                attrs[5] = { 5, 2, VK_FORMAT_R8G8B8A8_UINT, 0 };
                bind_count = 3;
                attr_count = 6;
            }

            VkPipelineVertexInputStateCreateInfo vi = {};
            vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
            vi.vertexBindingDescriptionCount = bind_count;
            vi.pVertexBindingDescriptions = binds;
            vi.vertexAttributeDescriptionCount = attr_count;
            vi.pVertexAttributeDescriptions = attrs;

            VkPipelineInputAssemblyStateCreateInfo ia = {};
            ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            ia.topology = desc.topology;

            VkPipelineViewportStateCreateInfo vp = {};
            vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
            vp.viewportCount = 1;
            vp.scissorCount = 1;

            VkPipelineRasterizationStateCreateInfo rs = {};
            rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            rs.polygonMode = VK_POLYGON_MODE_FILL;
            rs.cullMode = desc.cull;
            rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
            rs.lineWidth = 1.f;

            VkPipelineMultisampleStateCreateInfo ms = {};
            ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
            ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

            VkPipelineDepthStencilStateCreateInfo ds = {};
            ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
            ds.depthTestEnable = desc.depth ? VK_TRUE : VK_FALSE;
            ds.depthWriteEnable = desc.depth ? VK_TRUE : VK_FALSE;
            ds.depthCompareOp = desc.depth_compare;

            uint32_t color_count = desc.colors ? desc.colors : 1;
            std::vector<VkPipelineColorBlendAttachmentState> blends(color_count);
            if(desc.alpha_blend)
            {
                blends[0].blendEnable = VK_TRUE;
                blends[0].srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
                blends[0].dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
                blends[0].colorBlendOp = VK_BLEND_OP_ADD;
                blends[0].srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
                blends[0].dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
                blends[0].alphaBlendOp = VK_BLEND_OP_ADD;
                blends[0].colorWriteMask = 0xf;
                for(uint32_t i = 1; i < color_count; ++i)
                    blends[i].colorWriteMask = 0xf;
            }
            else
            {
                for(auto &b : blends)
                    b.colorWriteMask = 0xf;
            }

            VkPipelineColorBlendStateCreateInfo cb = {};
            cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            cb.attachmentCount = color_count;
            cb.pAttachments = blends.data();

            VkDynamicState dyn[3] = {
                VK_DYNAMIC_STATE_VIEWPORT,
                VK_DYNAMIC_STATE_SCISSOR,
                VK_DYNAMIC_STATE_LINE_WIDTH
            };
            VkPipelineDynamicStateCreateInfo dy = {};
            dy.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
            dy.dynamicStateCount = desc.dynamic_line_width ? 3u : 2u;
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
            gp.layout = desc.layout;
            gp.renderPass = desc.pass;

            VkPipeline pipe = VK_NULL_HANDLE;
            if(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &gp, nullptr, &pipe) != VK_SUCCESS)
                return VK_NULL_HANDLE;
            return pipe;
        }
    }
}
