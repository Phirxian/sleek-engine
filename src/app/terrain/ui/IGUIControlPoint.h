#pragma once

#include "sleek/gui/element/window.h"
#include "noisepp/core/Noise.h"
#include <vector>

namespace terrain
{
    class ModuleLayer;

    // Control-point editor for curve and terrace noise modules.
    class IGUIControlPoint : public sleek::gui::window
    {
        public:
            IGUIControlPoint(sleek::gui::Interface *ui, ModuleLayer *layer);
            bool manage(sleek::device::input *) noexcept override;
            void render() noexcept override;
        private:
            void apply();
            ModuleLayer *layer = nullptr;
            std::vector<sleek::math::vec2f> points;
            int selected = -1;
    };
}
