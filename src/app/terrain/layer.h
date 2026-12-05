#pragma once

#include "noisepp/core/NoisePrerequisites.h"
#include "sleek/math/math.h"

namespace terrain
{
    class Layer
    {
        public:
            Layer(sleek::u32 w = 256, sleek::u32 h = 256);
            ~Layer();

            void setData(sleek::u32 x, sleek::u32 y, noisepp::Real z);
            noisepp::Real getData(sleek::u32 x, sleek::u32 y) const;
            sleek::math::vec3f getnormal(sleek::u32 x, sleek::u32 y, noisepp::Real scale) const;

            sleek::u32 width() const { return Width > 0 ? Width - 1 : 0; }
            sleek::u32 height() const { return Height > 0 ? Height - 1 : 0; }
            noisepp::Real *pointor() const { return data; }

            void smooth(float factor = 1.f);
        private:
            sleek::u32 Width = 0;
            sleek::u32 Height = 0;
            noisepp::Real *data = nullptr;
    };
}
