#include "../sleek/start.h"
#include "Core.h"

int main(int argc, char **argv) noexcept
{
    Core core(exampleDriver(argc, argv, sleek::driver::RCTX_VK));
    core.run();
    return 0;
}

