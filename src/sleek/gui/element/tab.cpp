#include "tab.h"
#include "../interface.h"

namespace sleek
{
    namespace gui
    {
        tab::tab(Interface *ui) : frame(ui) {}

        void tab::layout()
        {
            int n = (int)headers.size();
            if(n < 1)
                return;
            auto sz = box.getSize();
            int w = sz.x / n;
            for(int i = 0; i < n; ++i)
            {
                int x0 = i * w;
                int x1 = (i + 1 == n) ? sz.x : (i + 1) * w;
                headers[i]->setSize({x1 - x0, header});
                headers[i]->move({x0, 0});
                pages[i]->move({0, header});
                pages[i]->setSize({sz.x, std::max(0, sz.y - header)});
            }
        }

        std::shared_ptr<frame> tab::addPage(const std::wstring &name, std::shared_ptr<frame> page)
        {
            auto button = std::make_shared<sleek::gui::button>(mom);
            button->setText(name);
            addChild(button);
            headers.push_back(button);
            if(!page)
                page = mom->addFrame();
            addChild(page);
            pages.push_back(page);
            layout();
            setActive(active);
            return page;
        }

        void tab::setActive(int index)
        {
            if(pages.empty())
                return;
            if(index < 0)
                index = 0;
            if(index >= (int)pages.size())
                index = (int)pages.size() - 1;
            active = index;
            for(int i = 0; i < (int)pages.size(); ++i)
                pages[i]->setVisible(i == active);
        }

        void tab::setSize(math::vec2i size) noexcept
        {
            frame::setSize(size);
            layout();
        }

        bool tab::manage(device::input *e) noexcept
        {
            if(!isVisible())
                return false;
            if(!frame::manage(e))
                return false;
            if(e->gui.code == IET_BUTTON_CLICKED)
            {
                for(int i = 0; i < (int)headers.size(); ++i)
                {
                    if(e->gui.called == headers[i].get())
                    {
                        setActive(i);
                        return true;
                    }
                }
            }
            return true;
        }
    }
}
