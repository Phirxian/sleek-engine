#include "../../device/device.h"
#include "vk_context.h"
#include "vk_driver.h"
#include "vk_texture.h"
#include "vk_fbo.h"
#include "vk_vao.h"
#include "vk_shader.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

#if defined __linux
    #include <X11/Xlib.h>
#endif

namespace sleek
{
    namespace driver
    {
        static bool vk_ok(VkResult result, const char *what) noexcept
        {
            if(result == VK_SUCCESS)
                return true;
            printf("vulkan: %s failed (%d)\n", what, (int)result);
            return false;
        }

        vk_context::vk_context(std::shared_ptr<device::Device> &d, std::shared_ptr<context> s) noexcept
            : context(d, s), aam(DAM_OFF),
              instance(VK_NULL_HANDLE), gpu(VK_NULL_HANDLE), device(VK_NULL_HANDLE),
              queue(VK_NULL_HANDLE), family(0),
              surface(VK_NULL_HANDLE), swapchain(VK_NULL_HANDLE),
              swap_format(VK_FORMAT_B8G8R8A8_UNORM), renderpass(VK_NULL_HANDLE), renderpass_load(VK_NULL_HANDLE),
              pool(VK_NULL_HANDLE), cmd(VK_NULL_HANDLE),
              slot_index(0),
              image_index(0), frame_stamp(0), active_pass(VK_NULL_HANDLE), active_extent{}, active_colors(1), active_depth(false), flat_2d(0), recording(false), in_pass(false), ready(false), swapchain_dirty(false), swapchain_hold_size(0, 0), swapchain_hold(0), pipe_cache(nullptr)
        {
            swap_extent = {0, 0};
            for(uint32_t i = 0; i < frames_in_flight; ++i)
                inflight[i] = {};

            VkApplicationInfo app = {};
            app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
            app.pApplicationName = "SleekThink";
            app.applicationVersion = VK_MAKE_VERSION(0, 6, 0);
            app.pEngineName = "SleekThink";
            app.engineVersion = VK_MAKE_VERSION(0, 6, 0);
            app.apiVersion = VK_API_VERSION_1_0;

            const char *extensions[] = {
                VK_KHR_SURFACE_EXTENSION_NAME,
                #if defined __linux
                VK_KHR_XLIB_SURFACE_EXTENSION_NAME
                #elif defined WIN32 || WIN64
                VK_KHR_WIN32_SURFACE_EXTENSION_NAME
                #endif
            };

            VkInstanceCreateInfo ici = {};
            ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
            ici.pApplicationInfo = &app;
            ici.enabledExtensionCount = 2;
            ici.ppEnabledExtensionNames = extensions;

            if(!vk_ok(vkCreateInstance(&ici, nullptr, &instance), "vkCreateInstance"))
                return;

            uint32_t count = 0;
            vkEnumeratePhysicalDevices(instance, &count, nullptr);
            if(!count)
            {
                printf("vulkan: no physical device\n");
                return;
            }

            std::vector<VkPhysicalDevice> gpus(count);
            vkEnumeratePhysicalDevices(instance, &count, gpus.data());
            gpu = gpus[0];

            VkPhysicalDeviceProperties props;
            vkGetPhysicalDeviceProperties(gpu, &props);
            printf("Vulkan device: %s\n", props.deviceName);
            printf("Vulkan api: %u.%u.%u\n",
                VK_VERSION_MAJOR(props.apiVersion),
                VK_VERSION_MINOR(props.apiVersion),
                VK_VERSION_PATCH(props.apiVersion));

            auto info = d->getInfo();
            #if defined __linux
                if(info.display && info.window)
                {
                    VkXlibSurfaceCreateInfoKHR sci = {};
                    sci.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
                    sci.dpy = (Display*)info.display;
                    sci.window = *(Window*)info.window;
                    vk_ok(vkCreateXlibSurfaceKHR(instance, &sci, nullptr, &surface), "vkCreateXlibSurfaceKHR");
                }
            #elif defined WIN32 || WIN64
                if(info.window)
                {
                    VkWin32SurfaceCreateInfoKHR sci = {};
                    sci.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
                    sci.hwnd = (HWND)info.window;
                    sci.hinstance = GetModuleHandle(nullptr);
                    vk_ok(vkCreateWin32SurfaceKHR(instance, &sci, nullptr, &surface), "vkCreateWin32SurfaceKHR");
                }
            #endif

            uint32_t families = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(gpu, &families, nullptr);
            std::vector<VkQueueFamilyProperties> qf(families);
            vkGetPhysicalDeviceQueueFamilyProperties(gpu, &families, qf.data());

            family = 0;
            for(uint32_t i = 0; i < families; ++i)
            {
                if(!(qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT))
                    continue;
                if(surface)
                {
                    VkBool32 present = VK_FALSE;
                    vkGetPhysicalDeviceSurfaceSupportKHR(gpu, i, surface, &present);
                    if(!present)
                        continue;
                }
                family = i;
                break;
            }

            float priority = 1.f;
            VkDeviceQueueCreateInfo qci = {};
            qci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
            qci.queueFamilyIndex = family;
            qci.queueCount = 1;
            qci.pQueuePriorities = &priority;

            const char *devext[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
            VkDeviceCreateInfo dci = {};
            dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
            dci.queueCreateInfoCount = 1;
            dci.pQueueCreateInfos = &qci;
            dci.enabledExtensionCount = surface ? 1u : 0u;
            dci.ppEnabledExtensionNames = devext;

            if(!vk_ok(vkCreateDevice(gpu, &dci, nullptr, &device), "vkCreateDevice"))
                return;

            vkGetDeviceQueue(device, family, 0, &queue);

            VkCommandPoolCreateInfo pci = {};
            pci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
            pci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
            pci.queueFamilyIndex = family;
            if(!vk_ok(vkCreateCommandPool(device, &pci, nullptr, &pool), "vkCreateCommandPool"))
                return;

            VkCommandBuffer buffers[frames_in_flight] = {};
            VkCommandBufferAllocateInfo cai = {};
            cai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
            cai.commandPool = pool;
            cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            cai.commandBufferCount = frames_in_flight;
            if(!vk_ok(vkAllocateCommandBuffers(device, &cai, buffers), "vkAllocateCommandBuffers"))
                return;

            VkSemaphoreCreateInfo sem = {};
            sem.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
            VkFenceCreateInfo fci = {};
            fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
            fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
            for(uint32_t i = 0; i < frames_in_flight; ++i)
            {
                inflight[i].cmd = buffers[i];
                vkCreateSemaphore(device, &sem, nullptr, &inflight[i].acquired);
                vkCreateSemaphore(device, &sem, nullptr, &inflight[i].rendered);
                vkCreateFence(device, &fci, nullptr, &inflight[i].flight);
            }
            cmd = inflight[0].cmd;

            viewport = info.size;
            ready = createSwapchain();
            printf("=========================================================================\n");
        }

        vk_context::~vk_context() noexcept
        {
            if(device)
                vkDeviceWaitIdle(device);

            destroySwapchain();

            for(uint32_t i = 0; i < frames_in_flight; ++i)
            {
                if(inflight[i].flight) vkDestroyFence(device, inflight[i].flight, nullptr);
                if(inflight[i].rendered) vkDestroySemaphore(device, inflight[i].rendered, nullptr);
                if(inflight[i].acquired) vkDestroySemaphore(device, inflight[i].acquired, nullptr);
            }
            if(pool) vkDestroyCommandPool(device, pool, nullptr);
            if(device) vkDestroyDevice(device, nullptr);
            if(surface) vkDestroySurfaceKHR(instance, surface, nullptr);
            if(instance) vkDestroyInstance(instance, nullptr);
        }

        void vk_context::destroySwapchain() noexcept
        {
            for(auto fb : frames)
                vkDestroyFramebuffer(device, fb, nullptr);
            frames.clear();

            for(auto view : views)
                vkDestroyImageView(device, view, nullptr);
            views.clear();
            images.clear();

            if(renderpass)
            {
                vkDestroyRenderPass(device, renderpass, nullptr);
                renderpass = VK_NULL_HANDLE;
            }
            if(renderpass_load)
            {
                vkDestroyRenderPass(device, renderpass_load, nullptr);
                renderpass_load = VK_NULL_HANDLE;
            }
            if(swapchain)
            {
                vkDestroySwapchainKHR(device, swapchain, nullptr);
                swapchain = VK_NULL_HANDLE;
            }
        }

        bool vk_context::createSwapchain() noexcept
        {
            if(!device || !surface)
                return false;

            VkSurfaceCapabilitiesKHR caps;
            if(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surface, &caps) != VK_SUCCESS)
                return false;
            if(caps.currentExtent.width == 0 || caps.currentExtent.height == 0)
                return false;

            uint32_t mode_count = 0;
            vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, &mode_count, nullptr);
            std::vector<VkPresentModeKHR> modes(mode_count);
            if(mode_count)
                vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, &mode_count, modes.data());
            VkPresentModeKHR present_mode = VK_PRESENT_MODE_FIFO_KHR;
            for(VkPresentModeKHR mode : modes)
            {
                if(mode == VK_PRESENT_MODE_MAILBOX_KHR)
                    present_mode = mode;
            }

            uint32_t format_count = 0;
            vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &format_count, nullptr);
            std::vector<VkSurfaceFormatKHR> formats(format_count);
            if(format_count)
                vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &format_count, formats.data());
            if(formats.empty())
                return false;

            VkSwapchainKHR retired = swapchain;
            swapchain = VK_NULL_HANDLE;
            destroySwapchain();

            swap_format = formats[0].format;
            for(auto &fmt : formats)
            {
                if(fmt.format == VK_FORMAT_B8G8R8A8_UNORM)
                {
                    swap_format = fmt.format;
                    break;
                }
            }

            if(caps.currentExtent.width != 0xFFFFFFFF)
                swap_extent = caps.currentExtent;
            else
            {
                swap_extent.width = (uint32_t)viewport.x;
                swap_extent.height = (uint32_t)viewport.y;
            }

            uint32_t image_count = caps.minImageCount;
            if(image_count < 2)
                image_count = 2;
            if(caps.maxImageCount && image_count > caps.maxImageCount)
                image_count = caps.maxImageCount;

            VkSwapchainCreateInfoKHR sci = {};
            sci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
            sci.surface = surface;
            sci.minImageCount = image_count;
            sci.imageFormat = swap_format;
            sci.imageColorSpace = formats[0].colorSpace;
            sci.imageExtent = swap_extent;
            sci.imageArrayLayers = 1;
            sci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
            sci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
            sci.preTransform = caps.currentTransform;
            sci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
            if(!(caps.supportedCompositeAlpha & sci.compositeAlpha))
                sci.compositeAlpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
            sci.presentMode = present_mode;
            sci.clipped = VK_TRUE;
            sci.oldSwapchain = retired;

            if(!vk_ok(vkCreateSwapchainKHR(device, &sci, nullptr, &swapchain), "vkCreateSwapchainKHR"))
            {
                swapchain = retired;
                return false;
            }
            if(retired)
                vkDestroySwapchainKHR(device, retired, nullptr);

            vkGetSwapchainImagesKHR(device, swapchain, &image_count, nullptr);
            images.resize(image_count);
            vkGetSwapchainImagesKHR(device, swapchain, &image_count, images.data());

            VkAttachmentDescription color = {};
            color.format = swap_format;
            color.samples = VK_SAMPLE_COUNT_1_BIT;
            color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            color.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            color.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

            VkAttachmentReference ref = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
            VkSubpassDescription sub = {};
            sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
            sub.colorAttachmentCount = 1;
            sub.pColorAttachments = &ref;

            VkRenderPassCreateInfo rp = {};
            rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
            rp.attachmentCount = 1;
            rp.pAttachments = &color;
            rp.subpassCount = 1;
            rp.pSubpasses = &sub;

            if(!vk_ok(vkCreateRenderPass(device, &rp, nullptr, &renderpass), "vkCreateRenderPass"))
                return false;

            color.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
            color.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            if(!vk_ok(vkCreateRenderPass(device, &rp, nullptr, &renderpass_load), "vkCreateRenderPass"))
                return false;

            views.resize(images.size());
            frames.resize(images.size());
            for(size_t i = 0; i < images.size(); ++i)
            {
                VkImageViewCreateInfo vi = {};
                vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
                vi.image = images[i];
                vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
                vi.format = swap_format;
                vi.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                vi.subresourceRange.levelCount = 1;
                vi.subresourceRange.layerCount = 1;
                if(!vk_ok(vkCreateImageView(device, &vi, nullptr, &views[i]), "vkCreateImageView"))
                    return false;

                VkFramebufferCreateInfo fi = {};
                fi.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
                fi.renderPass = renderpass;
                fi.attachmentCount = 1;
                fi.pAttachments = &views[i];
                fi.width = swap_extent.width;
                fi.height = swap_extent.height;
                fi.layers = 1;
                if(!vk_ok(vkCreateFramebuffer(device, &fi, nullptr, &frames[i]), "vkCreateFramebuffer"))
                    return false;
            }

            viewport.x = (int)swap_extent.width;
            viewport.y = (int)swap_extent.height;
            return true;
        }

        int vk_context::queryHardwareLimitation(int) const noexcept
        {
            return 0;
        }

        void vk_context::setAntialiasing(const AntiailiasingMode &i) noexcept
        {
            aam = i;
        }

        void vk_context::setViewport(const math::vec2i &i) noexcept
        {
            viewport = i;
        }

        AntiailiasingMode vk_context::getAntiailiasing() const noexcept
        {
            return aam;
        }

        math::vec2i vk_context::getViewport() const noexcept
        {
            return viewport;
        }

        std::shared_ptr<driver> vk_context::createDriver() noexcept
        {
            return std::make_shared<vk_driver>(win, getptr());
        }

        std::shared_ptr<identifier> vk_context::createTexture(texture *o, bool) const noexcept
        {
            return std::make_shared<vk_texture>(this, o);
        }

        std::shared_ptr<identifier> vk_context::createTextureArray(texture_array *o, bool) const noexcept
        {
            return std::make_shared<vk_texture>(this, o);
        }

        std::shared_ptr<identifier> vk_context::createTexture3d(texture3d *o, bool) const noexcept
        {
            return std::make_shared<vk_texture>(this, o);
        }

        std::shared_ptr<fbo> vk_context::createFBO(const math::vec2i &size, const std::vector<TextureFormat> &attachments, bool depth, bool) const noexcept
        {
            return std::make_shared<vk_fbo>(this, size, attachments, depth);
        }

        std::shared_ptr<identifier> vk_context::createVAO(mesh *o, VAO_ALIGNMENT v, VAO_ALIGNMENT e, bool) const noexcept
        {
            auto tmp = std::make_shared<vk_vao>(this, o, v, e);
            tmp->update();
            o->setIdentifier(tmp);
            return tmp;
        }

        std::shared_ptr<shader> vk_context::createShader(bool) const noexcept
        {
            return std::make_shared<vk_shader>(this);
        }

        std::shared_ptr<texture> vk_context::createScreenshot(const math::aabbox2du &rec) const noexcept
        {
            return std::make_shared<texture>(rec.getSize(), TXFMT_RGBA);
        }

        bool vk_context::testError(int line, const std::string &file) const noexcept
        {
            (void)line;
            (void)file;
            return ready;
        }

        bool vk_context::bind() noexcept
        {
            return ready;
        }

        void vk_context::begin(const math::pixel &color) noexcept
        {
            using clock = std::chrono::steady_clock;
            static clock::time_point previous{};
            constexpr auto refresh = std::chrono::microseconds(16667);
            clock::time_point now = clock::now();
            if(previous.time_since_epoch().count() != 0)
            {
                clock::time_point due = previous + refresh;
                if(now < due)
                {
                    std::this_thread::sleep_until(due);
                    now = clock::now();
                }
            }
            previous = now;

            clear = color;
            frame_stamp++;
            if(!ready || recording || !win)
                return;

            // Surface queries and swapchain creation round-trip through the same
            // X connection the window manager is waiting on. Doing either while
            // the user is still dragging the frame freezes the whole server.
            // The window size is already updated by the device event loop, so
            // wait until that size stops changing and only then talk to WSI.
            math::vec2i window_size = win->getInfo().size;
            if(window_size.x <= 0 || window_size.y <= 0)
                return;

            bool extent_differs = (uint32_t)window_size.x != swap_extent.width || (uint32_t)window_size.y != swap_extent.height;
            if(extent_differs || swapchain_dirty)
            {
                if(window_size != swapchain_hold_size)
                {
                    swapchain_hold_size = window_size;
                    swapchain_hold = 0;
                    return;
                }
                if(++swapchain_hold < 3)
                    return;

                flight_slot &pending = inflight[slot_index];
                if(vkWaitForFences(device, 1, &pending.flight, VK_TRUE, 0) == VK_TIMEOUT)
                    return;
                viewport = window_size;
                if(!createSwapchain())
                    return;
                swapchain_dirty = false;
                swapchain_hold = 0;
            }

            flight_slot &slot = inflight[slot_index];
            cmd = slot.cmd;
            vkWaitForFences(device, 1, &slot.flight, VK_TRUE, UINT64_MAX);
            // A non-zero timeout waits inside the X11 presentation engine. During a
            // resize the window manager holds a server grab until this client handles
            // ConfigureNotify, so an infinite acquire freezes both the app and X11.
            VkResult acquired_result = vkAcquireNextImageKHR(device, swapchain, 0, slot.acquired, VK_NULL_HANDLE, &image_index);
            if(acquired_result == VK_ERROR_OUT_OF_DATE_KHR)
            {
                swapchain_dirty = true;
                return;
            }
            if(acquired_result == VK_TIMEOUT || acquired_result == VK_NOT_READY)
                return;
            if(acquired_result == VK_SUBOPTIMAL_KHR)
                swapchain_dirty = true;
            else if(acquired_result != VK_SUCCESS)
                return;

            vkResetFences(device, 1, &slot.flight);
            vkResetCommandBuffer(cmd, 0);

            VkCommandBufferBeginInfo bi = {};
            bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
            vkBeginCommandBuffer(cmd, &bi);

            VkClearValue cv = {};
            cv.color.float32[0] = color.red / 255.f;
            cv.color.float32[1] = color.green / 255.f;
            cv.color.float32[2] = color.blue / 255.f;
            cv.color.float32[3] = color.alpha / 255.f;

            VkRenderPassBeginInfo rbi = {};
            rbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            rbi.renderPass = renderpass;
            rbi.framebuffer = frames[image_index];
            rbi.renderArea.extent = swap_extent;
            rbi.clearValueCount = 1;
            rbi.pClearValues = &cv;
            vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
            active_pass = renderpass;
            active_extent = swap_extent;
            active_colors = 1;
            active_depth = false;
            recording = true;
            in_pass = true;
        }

        void vk_context::endPass() noexcept
        {
            if(!in_pass)
                return;
            vkCmdEndRenderPass(cmd);
            in_pass = false;
        }

        void vk_context::beginExternalPass(VkRenderPass pass, VkFramebuffer fb, VkExtent2D extent, const VkClearValue *clears, uint32_t count, uint32_t colors, bool depth) noexcept
        {
            if(!recording)
                return;
            endPass();
            active_pass = pass;
            active_extent = extent;
            active_colors = colors ? colors : 1;
            active_depth = depth;
            VkRenderPassBeginInfo rbi = {};
            rbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            rbi.renderPass = pass;
            rbi.framebuffer = fb;
            rbi.renderArea.extent = extent;
            rbi.clearValueCount = count;
            rbi.pClearValues = clears;
            vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
            in_pass = true;
        }

        void vk_context::beginSwapchainPass(bool do_clear) noexcept
        {
            if(!recording || frames.empty())
                return;
            VkClearValue cv = {};
            cv.color.float32[0] = clear.red / 255.f;
            cv.color.float32[1] = clear.green / 255.f;
            cv.color.float32[2] = clear.blue / 255.f;
            cv.color.float32[3] = clear.alpha / 255.f;
            beginExternalPass(do_clear ? renderpass : renderpass_load, frames[image_index], swap_extent, &cv, 1, 1, false);
        }

        void vk_context::end() noexcept
        {
            if(!recording)
                return;

            endPass();
            vkEndCommandBuffer(cmd);

            VkPipelineStageFlags wait = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            VkSubmitInfo submit = {};
            submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
            submit.waitSemaphoreCount = 1;
            flight_slot &slot = inflight[slot_index];
            submit.pWaitSemaphores = &slot.acquired;
            submit.pWaitDstStageMask = &wait;
            submit.commandBufferCount = 1;
            submit.pCommandBuffers = &cmd;
            submit.signalSemaphoreCount = 1;
            submit.pSignalSemaphores = &slot.rendered;
            vkQueueSubmit(queue, 1, &submit, slot.flight);

            VkPresentInfoKHR present = {};
            present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
            present.waitSemaphoreCount = 1;
            present.pWaitSemaphores = &slot.rendered;
            present.swapchainCount = 1;
            present.pSwapchains = &swapchain;
            present.pImageIndices = &image_index;
            VkResult presented = vkQueuePresentKHR(queue, &present);
            if(presented == VK_ERROR_OUT_OF_DATE_KHR || presented == VK_SUBOPTIMAL_KHR)
                swapchain_dirty = true;

            recording = false;
            slot_index = (slot_index + 1) % frames_in_flight;
        }
    }
}
