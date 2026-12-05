#include "generator.h"
#include "sleek/device/device.h"
#include "sleek/driver/context.h"
#include "sleek/gui/interface.h"
#include "sleek/io/filesystem.h"
#include "../../examples/driver_arg.h"

int main(int argc, char **argv)
{
    sleek::device::Device_stub info(1024, 768, 32, false);
    auto screen = sleek::device::CreateDeviceWindowManager(sleek::device::DWM_AUTO, info);
    if(!screen)
        return 1;

    screen->setCaption("Terrain");
    auto context = sleek::driver::createContextRenderer(
        exampleDriver(argc, argv, sleek::driver::RCTX_OGL3), screen);
    context->setViewport(screen->getInfo().size);
    auto driver = context->createDriver();
    auto fs = sleek::io::createFilesystem(sleek::io::FILE_SYSTEM_TYPE::FST_STD);
    auto gui = sleek::gui::createGUIEnvironment(screen, driver);

    terrain::generator app(screen, driver, context, gui, fs);
    screen->setEventReceiver(&app);

    while(screen->run() && app.running())
    {
        if(!screen->ready())
            break;
        screen->begin();
        screen->manage();
        if(!app.running() || !screen->ready())
            break;
        context->bind();
        context->begin(0xFF2A3A3A);
        app.draw();
        context->end();
        screen->end();
    }
    screen->setEventReceiver(nullptr);
    context->bind();
    return 0;
}
