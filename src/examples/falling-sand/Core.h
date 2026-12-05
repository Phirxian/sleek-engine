#pragma once

#include "Game.h"
#include "../driver_arg.h"
#include "../sleek/gui/interface.h"
#include "../sleek/loader/loader.h"
#include "../sleek/io/filesystem.h"

class Core : public sleek::device::event
{
    public:
        Core(sleek::driver::RENDER_CONTEXT context = sleek::driver::RCTX_VK) noexcept;
        virtual ~Core() noexcept;

        sleek::gui::Interface* getGui() const noexcept;
        sleek::device::Device* getDevice() const noexcept;
        sleek::driver::driver* getDriver() const noexcept;
        sleek::driver::context* getContext() const noexcept;
        sleek::loader::loader* getLoader() const noexcept;
        sleek::io::filesystem* getFileSystem() const noexcept;

        bool manage(sleek::device::input *a) noexcept override;

        void update_title() noexcept;
        void run() noexcept;
    private:
        std::shared_ptr<sleek::gui::Interface> guienv;
        std::shared_ptr<sleek::device::Device> screen;
        std::shared_ptr<sleek::driver::driver> driver;
        std::shared_ptr<sleek::driver::context> renderer;
        std::shared_ptr<sleek::loader::loader> loader;
        std::shared_ptr<sleek::io::filesystem> fs;
        std::shared_ptr<sleek::driver::texture> pointor;
    private:
        sleek::math::timer time;
        Game *game;
};

