#pragma once

#if defined __linux
    #define VK_USE_PLATFORM_XLIB_KHR
#elif defined WIN32 || WIN64
    #define VK_USE_PLATFORM_WIN32_KHR
#endif

#include <vulkan/vulkan.h>
