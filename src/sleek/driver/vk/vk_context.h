#ifndef __VK_CONTEXT_HEADER__
#define __VK_CONTEXT_HEADER__

#include "vk.h"
#include "../context.h"

#include <vector>

namespace sleek
{
    namespace driver
    {
        class vk_pipeline_cache;

        class vk_context : public context
        {
            public:
                vk_context(std::shared_ptr<device::Device>&, std::shared_ptr<context> shared = nullptr) noexcept;
                virtual ~vk_context() noexcept;

                void setPipelineCache(vk_pipeline_cache *cache) noexcept { pipe_cache = cache; }
                vk_pipeline_cache *getPipelineCache() const noexcept { return pipe_cache; }

                virtual RENDER_CONTEXT getType() const noexcept
                {
                    return RCTX_VK;
                }

                virtual std::shared_ptr<driver>  createDriver() noexcept;
                virtual std::shared_ptr<texture> createScreenshot(const math::aabbox2du&) const noexcept;

                virtual std::shared_ptr<identifier> createTexture(texture *o, bool dsa = true) const noexcept;
                virtual std::shared_ptr<identifier> createTextureArray(texture_array*, bool dsa = true) const noexcept;
                virtual std::shared_ptr<identifier> createTexture3d(texture3d*, bool dsa = true) const noexcept;

                virtual std::shared_ptr<fbo>        createFBO(const math::vec2i &size, const std::vector<TextureFormat>&, bool depthattachment = false, bool dsa = true) const noexcept;
                virtual std::shared_ptr<identifier> createVAO(mesh *o, VAO_ALIGNMENT t = VAO_STATIC, VAO_ALIGNMENT e = VAO_STATIC, bool dsa = true) const noexcept;
                virtual std::shared_ptr<shader>     createShader(bool dsa = true) const noexcept;

                virtual void setViewport(const math::vec2i& i) noexcept;
                virtual void setAntialiasing(const AntiailiasingMode &i) noexcept;

                virtual AntiailiasingMode getAntiailiasing() const noexcept;
                virtual math::vec2i getViewport() const noexcept;

                virtual int queryHardwareLimitation(int) const noexcept;

                bool testError(int line, const std::string &file) const noexcept;

                virtual bool bind() noexcept;
                virtual void begin(const math::pixel &clearcolor = math::pixel(0xFFAAFFFF)) noexcept;
                virtual void end() noexcept;

                VkDevice getDevice() const noexcept { return device; }
                VkPhysicalDevice getGpu() const noexcept { return gpu; }
                uint32_t getQueueFamily() const noexcept { return family; }
                VkQueue getQueue() const noexcept { return queue; }
                bool isInsidePass() const noexcept { return in_pass; }
                void endPass() noexcept;
                void beginSwapchainPass(bool clear) noexcept;
                void beginExternalPass(VkRenderPass, VkFramebuffer, VkExtent2D, const VkClearValue*, uint32_t, uint32_t colors, bool depth) noexcept;
                VkRenderPass getActivePass() const noexcept { return active_pass; }
                VkExtent2D getActiveExtent() const noexcept { return active_extent; }
                uint32_t getActiveColors() const noexcept { return active_colors; }
                bool getActiveDepth() const noexcept { return active_depth; }
                void push2D() noexcept { flat_2d++; }
                void pop2D() noexcept { if(flat_2d) flat_2d--; }
                bool is2D() const noexcept { return flat_2d != 0; }
                
                VkCommandBuffer getCommandBuffer() const noexcept { return cmd; }
                VkRenderPass getRenderPass() const noexcept { return renderpass; }
                VkExtent2D getExtent() const noexcept { return swap_extent; }
                bool isRecording() const noexcept { return recording; }
                uint32_t getFrameStamp() const noexcept { return frame_stamp; }
                uint32_t getFrameSlot() const noexcept { return slot_index; }
                static constexpr uint32_t frames_in_flight = 1;
            protected:
                void destroySwapchain() noexcept;
                bool createSwapchain() noexcept;

                math::vec2i viewport;
                AntiailiasingMode aam;
                math::pixel clear;

                VkInstance instance;
                VkPhysicalDevice gpu;
                VkDevice device;
                VkQueue queue;
                uint32_t family;

                VkSurfaceKHR surface;
                VkSwapchainKHR swapchain;
                VkFormat swap_format;
                VkExtent2D swap_extent;
                VkRenderPass renderpass;
                VkRenderPass renderpass_load;
                struct flight_slot
                {
                    VkCommandBuffer cmd;
                    VkSemaphore acquired;
                    VkSemaphore rendered;
                    VkFence flight;
                };

                VkCommandPool pool;
                VkCommandBuffer cmd;
                flight_slot inflight[frames_in_flight];
                uint32_t slot_index;

                std::vector<VkImage> images;
                std::vector<VkImageView> views;
                std::vector<VkFramebuffer> frames;

                uint32_t image_index;
                uint32_t frame_stamp;
                VkRenderPass active_pass;
                VkExtent2D active_extent;
                uint32_t active_colors;
                bool active_depth;
                u32 flat_2d;
                bool recording;
                bool in_pass;
                bool ready;
                bool swapchain_dirty;
                math::vec2i swapchain_hold_size;
                uint32_t swapchain_hold;
                vk_pipeline_cache *pipe_cache;
            private:
        };
    }
}

#endif
