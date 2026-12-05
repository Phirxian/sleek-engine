#include "graph.h"
#include "../interface.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace sleek
{
    namespace gui
    {
        graph::graph(Interface *ui) noexcept : frame(ui)
        {
            setTextColor({255, 165, 0, 255});
            setTextSize(11);
        }

        void graph::setName(const std::wstring &n) noexcept
        {
            name = n;
            int width = std::max(1, box.getSize().x);
            raw.assign(width, 0);
            plot.assign(width, 0);
            peak = 1;
            rate = std::max(1, box.getSize().y - 10) / (f32)peak;
            addValue(0);
        }

        void graph::fit(s32 next) noexcept
        {
            peak = std::max(next, (s32)1);
            int height = std::max(1, box.getSize().y - 10);
            rate = (f32)height / (f32)peak;
            plot.resize(raw.size());
            for(size_t i = 0; i < raw.size(); ++i)
                plot[i] = (s32)std::ceil(raw[i] * rate);
        }

        void graph::addValue(s32 val) noexcept
        {
            if(raw.empty())
                return;
            if(val > peak)
                fit(val);
            last = val;
            raw.push_back(val);
            plot.push_back((s32)std::ceil(val * rate));
            if(raw.front() >= peak)
            {
                s32 hi = 1;
                for(size_t i = 1; i < raw.size(); ++i)
                    hi = std::max(hi, raw[i]);
                fit(hi);
            }
            raw.erase(raw.begin());
            plot.erase(plot.begin());
            setText(name + L": " + std::to_wstring(last));
        }

        void graph::render() noexcept
        {
            if(!show || !mom)
                return;
            auto draw = mom->getDrawManager();
            draw->setActiveMaterial(mom->getTheme()->getSolidMaterial());
            draw->drawCube(box, {0.f, 0.f, 0.f}, {0, 0, 0, 223});

            auto a = box.getUpperLeft();
            auto b = box.getLowerRight();
            math::pixel white(255, 255, 255, 255);
            draw->drawLine(a, {b.x, a.y}, white);
            draw->drawLine({b.x, a.y}, b, white);
            draw->drawLine(b, {a.x, b.y}, white);
            draw->drawLine({a.x, b.y}, a, white);

            for(size_t i = 1; i < plot.size(); ++i)
            {
                draw->drawLine(
                    {a.x + (s32)(i - 1), b.y - plot[i - 1]},
                    {a.x + (s32)i, b.y - plot[i]},
                    white);
            }

            if(auto tex = getFontCache())
                draw->drawTexture(tex.get(), a + math::vec2i(2, 1), {0.f, 0.f, 0.f}, {1.f, 1.f}, getTextColor());
        }
    }
}
