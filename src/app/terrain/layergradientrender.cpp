#include "layergradientrender.h"

namespace terrain
{
    namespace
    {
        struct Stop { float v; float r, g, b, a; };

        Stop sample(float t)
        {
            const Stop g[] = {
                {-1.00f, 0, 0, 0, 0},
                {-0.50f, 0, 0, 0, 1},
                { 0.00f, 1, 0, 0, 1},
                { 0.50f, 0, 1, 0, 1},
                { 1.00f, 0, 0, 1, 1}
            };
            if(t <= g[0].v) return g[0];
            for(int i = 0; i < 4; ++i)
            {
                if(t <= g[i + 1].v)
                {
                    float u = (t - g[i].v) / (g[i + 1].v - g[i].v);
                    Stop s;
                    s.v = t;
                    s.r = g[i].r * (1.f - u) + g[i + 1].r * u;
                    s.g = g[i].g * (1.f - u) + g[i + 1].g * u;
                    s.b = g[i].b * (1.f - u) + g[i + 1].b * u;
                    s.a = g[i].a * (1.f - u) + g[i + 1].a * u;
                    return s;
                }
            }
            return g[4];
        }
    }

    void LayerGradientRender::renderImage(const Layer *layer, sleek::driver::texture *image) const
    {
        if(!layer || !image)
            return;
        auto dim = image->getDimension();
        for(int y = 0; y < dim.y; ++y)
        for(int x = 0; x < dim.x; ++x)
        {
            sleek::u32 sx = (sleek::u32)((float)x / (float)dim.x * layer->width());
            sleek::u32 sy = (sleek::u32)((float)y / (float)dim.y * layer->height());
            if(sx > layer->width()) sx = layer->width();
            if(sy > layer->height()) sy = layer->height();
            auto c = sample((float)layer->getData(sx, sy));
            image->setPixel({x, y}, sleek::math::pixel(
                (sleek::u8)glm::clamp(c.r * 255.f, 0.f, 255.f),
                (sleek::u8)glm::clamp(c.g * 255.f, 0.f, 255.f),
                (sleek::u8)glm::clamp(c.b * 255.f, 0.f, 255.f),
                (sleek::u8)glm::clamp(c.a * 255.f, 0.f, 255.f)));
        }
    }
}
