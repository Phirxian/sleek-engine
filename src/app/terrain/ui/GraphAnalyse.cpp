#include "GraphAnalyse.h"
#include "../module/ModuleLayer.h"
#include "sleek/gui/interface.h"

namespace terrain
{
    GraphAnalyse::GraphAnalyse(sleek::gui::Interface *ui) : frame(ui) {}

    void GraphAnalyse::setNodes(const std::vector<ModuleLayer*> &n)
    {
        nodes = n;
    }

    void GraphAnalyse::setWires(const std::vector<std::pair<sleek::math::vec2i, sleek::math::vec2i>> &w)
    {
        wires = w;
    }

    void GraphAnalyse::setRubber(sleek::math::vec2i from, sleek::math::vec2i to, bool on)
    {
        rubberFrom = from;
        rubberTo = to;
        rubber = on;
    }

    bool GraphAnalyse::manage(sleek::device::input *e) noexcept
    {
        if(!isVisible())
            return false;
        return frame::manage(e);
    }

    void GraphAnalyse::render() noexcept
    {
        if(!isVisible())
            return;
        frame::render();
        auto d = mom->getDrawManager();
        for(auto &w : wires)
            d->drawLine(w.first, w.second, {255, 255, 255, 255});
        if(rubber)
            d->drawLine(rubberFrom, rubberTo, {255, 255, 255, 255});
    }
}
