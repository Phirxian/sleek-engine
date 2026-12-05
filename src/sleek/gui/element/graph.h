#pragma once

#include "frame.h"
#include <vector>

namespace sleek
{
    namespace gui
    {
        // One-pixel sparkline with a label, matching the original IGUIGraph.
        class graph : public frame
        {
            public:
                explicit graph(Interface *) noexcept;

                void setName(const std::wstring &) noexcept;
                void addValue(s32) noexcept;

                void render() noexcept override;
            private:
                void fit(s32 peak) noexcept;

                std::wstring name;
                std::vector<s32> raw;
                std::vector<s32> plot;
                s32 peak = 1;
                s32 last = 0;
                f32 rate = 1.f;
        };
    }
}
