#pragma once

#include "sleek/gui/element/frame.h"
#include <vector>
#include <memory>

namespace terrain
{
    class ModuleLayer;

    // Draws the noise-graph wires between module sockets.
    class GraphAnalyse : public sleek::gui::frame
    {
        public:
            explicit GraphAnalyse(sleek::gui::Interface *ui);
            void setNodes(const std::vector<ModuleLayer*> &nodes);
            void setWires(const std::vector<std::pair<sleek::math::vec2i, sleek::math::vec2i>> &wires);
            void setRubber(sleek::math::vec2i from, sleek::math::vec2i to, bool on);
            bool manage(sleek::device::input *) noexcept override;
            void render() noexcept override;
        private:
            std::vector<ModuleLayer*> nodes;
            std::vector<std::pair<sleek::math::vec2i, sleek::math::vec2i>> wires;
            sleek::math::vec2i rubberFrom, rubberTo;
            bool rubber = false;
    };
}
