#include "layer.h"
#include <cmath>

namespace terrain
{
    Layer::Layer(sleek::u32 w, sleek::u32 h)
    {
        Width = w + 1;
        Height = h + 1;
        data = new noisepp::Real[(Width + 1) * (Height + 1) + 1]();
    }

    Layer::~Layer()
    {
        delete[] data;
    }

    void Layer::setData(sleek::u32 x, sleek::u32 y, noisepp::Real z)
    {
        if(x <= Width && y <= Height)
            data[x * Height + y] = z;
    }

    noisepp::Real Layer::getData(sleek::u32 x, sleek::u32 y) const
    {
        if(x <= Width && y <= Height)
            return data[x * Height + y];
        return 0;
    }

    sleek::math::vec3f Layer::getnormal(sleek::u32 x, sleek::u32 y, noisepp::Real s) const
    {
        const noisepp::Real zc = getData(x, y);
        noisepp::Real zl, zr, zu, zd;
        if(x == 0) { zr = getData(x + 1, y); zl = zc + zc - zr; }
        else if(x + 1 >= Width) { zl = getData(x - 1, y); zr = zc + zc - zl; }
        else { zr = getData(x + 1, y); zl = getData(x - 1, y); }

        if(y == 0) { zd = getData(x, y + 1); zu = zc + zc - zd; }
        else if(y + 1 >= Height) { zu = getData(x, y - 1); zd = zc + zc - zu; }
        else { zd = getData(x, y + 1); zu = getData(x, y - 1); }

        sleek::math::vec3f n(s * 2.f * (zl - zr), 4.f, s * 2.f * (zd - zu));
        float len = glm::length(n);
        if(len > 1e-6f)
            n /= len;
        return n;
    }

    void Layer::smooth(float factor)
    {
        noisepp::Real *next = new noisepp::Real[(Width + 1) * (Height + 1) + 1];
        for(sleek::u32 x = 0; x < Width; ++x)
        for(sleek::u32 y = 0; y < Height; ++y)
        {
            noisepp::Real acc = 0;
            int n = 0;
            for(int ox = -1; ox <= 1; ++ox)
            for(int oy = -1; oy <= 1; ++oy)
            {
                int xx = (int)x + ox;
                int yy = (int)y + oy;
                if(xx < 0 || yy < 0 || xx >= (int)Width || yy >= (int)Height)
                    continue;
                acc += getData(xx, yy);
                ++n;
            }
            noisepp::Real avg = n ? acc / n : getData(x, y);
            next[x * Height + y] = getData(x, y) * (1.f - factor) + avg * factor;
        }
        delete[] data;
        data = next;
    }
}
