#ifndef VK_DRIVER
#define VK_DRIVER

#include "vk.h"
#include "vk_pipeline_cache.h"
#include "../driver.h"
#include <memory>
#include <vector>

namespace sleek
{
    namespace driver
    {
        class vk_driver : public driver
        {
            public:
                vk_driver(std::shared_ptr<device::Device>, std::shared_ptr<context>) noexcept;
                virtual ~vk_driver() noexcept;

                virtual void pushScissor(math::aabbox2di box);
                virtual math::aabbox2di popScissor();
                virtual void clearScissor();

                virtual void drawPixel(const math::vec2i, const math::pixel c = {}) const noexcept;
                virtual void drawPixel(const math::vec3f, const math::pixel c = {}) const noexcept;
                virtual void drawLine(const math::vec2i, const math::vec2i, const math::pixel c = {}) const noexcept;
                virtual void drawLine(const math::vec3f, const math::vec3f, const math::pixel c = {}) const noexcept;
                virtual void drawArc(const math::vec2i, u32, u32, u32, const math::pixel c = {}) const noexcept;

                virtual void drawCube(const math::aabbox2di, const math::vec3f rot, const math::pixel upperleft, const math::pixel upperright, const math::pixel lowerleft, const math::pixel lowerright) const noexcept;
                virtual void drawCube(const math::aabbox2di, const math::vec3f rot = {0, 0, 0}, const math::pixel c = {}) const noexcept;
                virtual void drawCube(const math::aabbox3df, const math::vec3f rot = {0, 0, 0}, const math::pixel c = {}) const noexcept;
                virtual void drawCube(const math::vec2i, const math::vec2i, const math::vec3f rot = {0, 0, 0}, const math::pixel c = {}) const noexcept;
                virtual void drawCube(const math::vec3f, const math::vec3f, const math::vec3f rot = {0, 0, 0}, const math::pixel c = {}) const noexcept;

                virtual void drawCircle(const math::vec2i pos, u32 radius = 5.f, const math::pixel c = {}) const noexcept;

                virtual void drawPolygon(const math::vec2i, const math::vec2i, const math::vec2i, const math::pixel c = {}) const noexcept;
                virtual void drawPolygon(const math::vec3f, const math::vec3f, const math::vec3f, const math::pixel c = {}) const noexcept;
                virtual void drawPolygonList(const math::vec2i *a, u32 n, const math::vec2i, const math::vec3f rot = {0, 0, 0}, const math::pixel c = {}) const noexcept;
                virtual void drawPolygonList(const math::vec3f *a, u32 n, const math::vec3f, const math::vec3f rot = {0, 0, 0}, const math::pixel c = {}) const noexcept;

                virtual void drawFBO(fbo*) const noexcept;

                virtual void drawTexture(texture*, const math::vec2i pos = {0, 0}, const math::vec3f rot = {0, 0, 0}, const math::vec2f uv = {1.f, 1.f}, const math::pixel clr = {255,255,255,255}) const noexcept;
                virtual void drawTexture(texture*, const math::vec3f pos = {0, 0, 0}, const math::vec3f rot = {0, 0, 0}, const math::vec2f uv = {1.f, 1.f}, const math::pixel clr = {255,255,255,255}) const noexcept;

                virtual void drawTextureCenter(texture*, const math::vec2i pos = {0, 0}, const math::vec3f rot = {0, 0, 0}, const math::vec2f uv = {1.f, 1.f}, const math::pixel clr = {255,255,255,255}) const noexcept;
                virtual void drawTextureCenter(texture*, const math::vec3f pos = {0, 0, 0}, const math::vec3f rot = {0, 0, 0}, const math::vec2f uv = {1.f, 1.f}, const math::pixel clr = {255,255,255,255}) const noexcept;

                virtual void drawTextureScale(texture*, const math::vec2i pos = {0, 0}, const math::vec3f rot = {0, 0, 0}, const math::vec3f scl = {0, 0, 0}, const math::vec2f uv = {1.f, 1.f}, const math::pixel clr = {255,255,255,255}) const noexcept;
                virtual void drawTextureScale(texture*, const math::vec3f pos = {0, 0, 0}, const math::vec3f rot = {0, 0, 0}, const math::vec3f scl = {0, 0, 0}, const math::vec2f uv = {1.f, 1.f}, const math::pixel clr = {255,255,255,255}) const noexcept;

                virtual void drawMesh(mesh*, math::vec3f, math::vec3f rot = {0, 0, 0}) const noexcept;

                virtual void setActiveMaterial(std::shared_ptr<material>) noexcept;
                virtual std::shared_ptr<material> getActiveMaterial() const noexcept;

                virtual void ObjectRenderBegin() const noexcept;
                virtual void ObjectRenderEnd() const noexcept;

                virtual void beginTo2D() const noexcept;
                virtual void endFrom2D() const noexcept;
            private:
                struct vtx
                {
                    float x, y, z, u;
                    float v, pad0, pad1, pad2;
                    float r, g, b, a;
                };

                enum class batch
                {
                    points,
                    lines,
                    line_strip,
                    triangles,
                    quads
                };

                bool ensureResources() const noexcept;
                bool ensureBuiltinPipes() const noexcept;
                VkPipeline builtinPipe(batch) const noexcept;
                void submit(batch, const vtx*, u32 count, VkImageView view = VK_NULL_HANDLE) const noexcept;
                void updateScissor() const noexcept;
                math::mat4f mvp() const noexcept;
                static vtx colorOf(const math::pixel&) noexcept;

                mutable std::unique_ptr<vk_pipeline_cache> pipe_cache;
                mutable VkPipelineLayout layout;
                mutable VkPipeline pipe_points;
                mutable VkPipeline pipe_lines;
                mutable VkPipeline pipe_strip;
                mutable VkPipeline pipe_triangles;
                mutable VkShaderModule vert_module;
                mutable VkShaderModule frag_module;
                mutable VkBuffer vertices;
                mutable VkDeviceMemory vertex_memory;
                mutable void *vertex_map;
                mutable u32 vertex_offset;
                mutable u32 vertex_base;
                mutable u32 vertex_capacity;
                mutable uint32_t baked_stamp;
                mutable VkRenderPass baked_pass;
                mutable uint32_t baked_colors;
                mutable bool baked_depth;
                mutable VkPipeline bound_pipe;
                mutable VkDescriptorSet bound_set;
                mutable float bound_width;
                mutable bool resources_ready;
                mutable bool wide_lines;
                mutable VkDescriptorSetLayout set_layout;
                mutable VkDescriptorPool pool;
                struct desc_slot { VkImageView view; VkDescriptorSet set; };
                mutable std::vector<desc_slot> desc_cache;
                mutable VkSampler sampler;
                mutable VkImage white_image;
                mutable VkImageView white_view;
                mutable VkDeviceMemory white_memory;

                mutable std::vector<math::mat4f> projection;
                mutable std::vector<math::mat4f> model;
        };
    }
}

#endif
