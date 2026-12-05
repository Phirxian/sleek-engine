#pragma once

#include "frame.h"
#include "button.h"
#include <memory>
#include <vector>

namespace sleek
{
    namespace gui
    {
        class tab : public frame
        {
            public:
                explicit tab(Interface *ui);
                INTERFACE_GUI_CODE getType() const noexcept override { return IGT_FRAME; }

                std::shared_ptr<frame> addPage(const std::wstring &name, std::shared_ptr<frame> page = nullptr);
                void setActive(int index);
                int getActive() const { return active; }
                void setSize(math::vec2i) noexcept override;
                bool manage(device::input *) noexcept override;
            private:
                void layout();
                int header = 16;
                int active = 0;
                std::vector<std::shared_ptr<button>> headers;
                std::vector<std::shared_ptr<frame>> pages;
        };
    }
}
