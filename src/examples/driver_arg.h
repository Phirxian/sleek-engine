#pragma once

#include "../sleek/driver/context.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

inline sleek::driver::RENDER_CONTEXT exampleDriver(int argc, char **argv, sleek::driver::RENDER_CONTEXT fallback)
{
    for(int i = 1; i < argc; ++i)
    {
        if(std::strcmp(argv[i], "--driver") != 0)
            continue;
        if(i + 1 >= argc)
        {
            std::fprintf(stderr, "--driver needs ogl3 or vk\n");
            std::exit(1);
        }
        const char *name = argv[++i];
        if(std::strcmp(name, "ogl3") == 0)
            return sleek::driver::RCTX_OGL3;
        if(std::strcmp(name, "vk") == 0)
            return sleek::driver::RCTX_VK;
        std::fprintf(stderr, "unknown driver '%s' (ogl3, vk)\n", name);
        std::exit(1);
    }
    return fallback;
}
