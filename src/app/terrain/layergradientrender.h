#pragma once

#include "layer.h"
#include "sleek/driver/texture.h"

namespace terrain
{
    // Maps a noise layer through the same five-stop gradient used by the
    // original LayerGradientRender (black, red, green, blue).
    class LayerGradientRender
    {
        public:
            void renderImage(const Layer *layer, sleek::driver::texture *image) const;
    };
}
