#pragma once

#include "frame.h"

namespace sleek
{
    namespace gui
    {
        // Number field with up and down buttons, matching Irrlicht's spin box.
        class spinbox : public frame
        {
            public:
                explicit spinbox(Interface *) noexcept;

                INTERFACE_GUI_CODE getType() const noexcept override { return IGT_EDITBOX; }

                void setValue(f32) noexcept;
                void setRange(f32 lo, f32 hi) noexcept;
                void setStepSize(f32) noexcept;
                void setDecimalPlaces(s32) noexcept;
                f32 getValue() const noexcept { return value; }

                bool manage(device::input *) noexcept override;
                void render() noexcept override;
            private:
                void refresh() noexcept;
                void commit() noexcept;
                bool parseEdit(f32 &out) const noexcept;
                void regions(math::aabbox2di &field, math::aabbox2di &up, math::aabbox2di &down) const noexcept;

                f32 value = 0.f;
                f32 step = 1.f;
                f32 lo = -1.e9f;
                f32 hi = 1.e9f;
                s32 places = 2;
                bool editing = false;
                bool focused = false;
                bool upHot = false;
                bool downHot = false;
                std::wstring edit;
        };
    }
}
