#pragma once

#include "sleek/math/math.h"
#include "sleek/driver/driver.h"
#include <vector>

namespace terrain
{
    class Quad;
    class HeightField;

    class Cells
    {
        public:
            Cells(HeightField *root, float qsize, sleek::math::vec2i origin);
            ~Cells();

            sleek::u32 OnAnimate(const sleek::math::vec3f &camera);
            void render(sleek::driver::driver *drawer, const sleek::math::vec3f &origin);
            bool asSwitchedRender() const { return last == CorQ; }

            std::vector<Quad*> data;
            sleek::math::aabbox3df boundingbox;
        protected:
            Quad *cell = nullptr;
            bool CorQ = true;
            bool last = true;
            HeightField *root = nullptr;
            friend class HeightField;
    };
}
