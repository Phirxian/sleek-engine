#include "IGUIControlPoint.h"
#include <algorithm>
#include <cmath>
#include "../module/ModuleLayer.h"
#include "noisepp/core/NoiseCurve.h"
#include "noisepp/core/NoiseTerrace.h"
#include "sleek/gui/interface.h"

namespace terrain
{
    IGUIControlPoint::IGUIControlPoint(sleek::gui::Interface *ui, ModuleLayer *layer)
        : window(ui), layer(layer)
    {
        setText(L"control points");
        setSize({220, 180});
        points = {{-1.f, -1.f}, {0.f, 0.f}, {1.f, 1.f}};
        apply();
    }

    void IGUIControlPoint::apply()
    {
        if(!layer || !layer->module())
            return;
        auto *mod = layer->module();
        if(auto *curve = dynamic_cast<noisepp::CurveModule*>(mod))
        {
            curve->clearControlPoints();
            for(auto &p : points)
                curve->addControlPoint(p.x, p.y);
        }
        else if(auto *terrace = dynamic_cast<noisepp::TerraceModule*>(mod))
        {
            terrace->clearControlPoints();
            for(auto &p : points)
                terrace->addControlPoint(p.x);
        }
    }

    bool IGUIControlPoint::manage(sleek::device::input *e) noexcept
    {
        if(window::manage(e))
            return true;
        if(!e)
            return false;
        auto box = getBoundingBox();
        sleek::math::aabbox2di plot(
            box.getUpperLeft() + sleek::math::vec2i(10, 28),
            box.getLowerRight() - sleek::math::vec2i(10, 28));
        if(e->type == sleek::device::EVENT_MOUSSE_DOWN && e->mouse[sleek::device::MOUSE_LEFT])
        {
            auto add = sleek::math::aabbox2di(box.getLowerRight() - sleek::math::vec2i(70, 24), box.getLowerRight() - sleek::math::vec2i(8, 6));
            if(add.intersect(e->mouse_pos))
            {
                points.push_back({0.f, 0.f});
                apply();
                return true;
            }
            if(plot.intersect(e->mouse_pos) && !points.empty())
            {
                auto sz = plot.getSize();
                float nx = ((float)(e->mouse_pos.x - plot.getUpperLeft().x) / (float)std::max(1, sz.x)) * 2.f - 1.f;
                float ny = 1.f - ((float)(e->mouse_pos.y - plot.getUpperLeft().y) / (float)std::max(1, sz.y)) * 2.f;
                selected = 0;
                float best = 1e9f;
                for(int i = 0; i < (int)points.size(); ++i)
                {
                    float d = std::abs(points[i].x - nx);
                    if(d < best) { best = d; selected = i; }
                }
                points[selected] = {nx, ny};
                apply();
                return true;
            }
        }
        return false;
    }

    void IGUIControlPoint::render() noexcept
    {
        window::render();
        auto d = mom->getDrawManager();
        auto box = getBoundingBox();
        sleek::math::vec2i a = box.getUpperLeft() + sleek::math::vec2i(10, 28);
        sleek::math::vec2i b = box.getLowerRight() - sleek::math::vec2i(10, 28);
        d->drawLine(a, {b.x, a.y}, {80, 80, 80, 255});
        d->drawLine({b.x, a.y}, b, {80, 80, 80, 255});
        d->drawLine(b, {a.x, b.y}, {80, 80, 80, 255});
        d->drawLine({a.x, b.y}, a, {80, 80, 80, 255});
        auto sz = b - a;
        auto map = [&](sleek::math::vec2f p) {
            return sleek::math::vec2i(
                a.x + (int)((p.x * 0.5f + 0.5f) * sz.x),
                a.y + (int)((1.f - (p.y * 0.5f + 0.5f)) * sz.y));
        };
        for(size_t i = 1; i < points.size(); ++i)
            d->drawLine(map(points[i - 1]), map(points[i]), {220, 180, 40, 255});
        for(auto &p : points)
        {
            auto q = map(p);
            d->drawLine(q - sleek::math::vec2i(3, 0), q + sleek::math::vec2i(3, 0), {255, 255, 255, 255});
        }
    }
}
