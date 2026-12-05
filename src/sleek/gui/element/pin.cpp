#include "pin.h"
#include "../interface.h"
#include "../theme.h"
#include "../../driver/driver.h"
#include <cmath>

namespace sleek
{
    namespace gui
    {
        pin_input::pin_input(pin_board *ctx, Interface *ui) : frame(ui), board(ctx)
        {
            board->inputs.push_back(this);
        }

        pin_input::~pin_input()
        {
            for(auto it = board->inputs.begin(); it != board->inputs.end(); ++it)
                if(*it == this)
                {
                    board->inputs.erase(it);
                    break;
                }
        }

        void pin_input::setTexture(std::shared_ptr<driver::texture> tex) { texture = tex; }

        void pin_input::setLink(pin_output *out)
        {
            link = out;
            if(out && out->getTexture())
                texture = out->getTexture();
        }

        bool pin_input::manage(device::input *e) noexcept
        {
            if(!e || !isVisible())
                return false;
            if(e->type == device::EVENT_MOUSSE_MOVED)
                hovered = getBoundingBox().intersect(e->mouse_pos);
            return false;
        }

        void pin_input::render() noexcept
        {
            if(!isVisible())
                return;
            auto d = mom->getDrawManager();
            if(mom->getTheme())
                d->setActiveMaterial(mom->getTheme()->getSolidMaterial());
            if(texture)
            {
                auto c = getBoundingBox().getCenter();
                d->drawTextureScale(texture.get(), c - math::vec2i(8, 8), {0, 0, 0}, {16, 16, 1}, {1.f, 1.f}, {255, 255, 255, 255});
            }
        }

        pin_output::pin_output(pin_board *ctx, Interface *ui) : frame(ui), board(ctx)
        {
            board->outputs.push_back(this);
        }

        pin_output::~pin_output()
        {
            selected = false;
            for(auto *in : board->inputs)
                if(in && in->getLink() == this)
                    in->setLink(nullptr);
            for(auto it = board->outputs.begin(); it != board->outputs.end(); ++it)
                if(*it == this)
                {
                    board->outputs.erase(it);
                    break;
                }
        }

        void pin_output::setTexture(std::shared_ptr<driver::texture> tex) { texture = tex; }

        bool pin_output::manage(device::input *e) noexcept
        {
            if(!e || !isVisible())
                return false;
            if(e->type == device::EVENT_MOUSSE_DOWN && e->mouse[device::MOUSE_LEFT])
            {
                selected = getBoundingBox().intersect(e->mouse_pos);
                if(selected)
                {
                    board->cursor = e->mouse_pos;
                    return true;
                }
            }
            if(e->type == device::EVENT_MOUSSE_UP && selected)
            {
                for(auto *in : board->inputs)
                    if(in && in->isHovered())
                        in->setLink(this);
                selected = false;
                return true;
            }
            if(selected && e->type == device::EVENT_MOUSSE_MOVED)
                board->cursor = e->mouse_pos;
            return false;
        }

        void pin_output::render() noexcept
        {
            if(!isVisible())
                return;
            auto d = mom->getDrawManager();
            if(mom->getTheme())
                d->setActiveMaterial(mom->getTheme()->getSolidMaterial());
            if(texture)
            {
                auto c = getBoundingBox().getCenter();
                d->drawTextureScale(texture.get(), c - math::vec2i(8, 8), {0, 0, 0}, {16, 16, 1}, {1.f, 1.f}, {255, 255, 255, 255});
            }
        }

        pin_board::pin_board(Interface *ui) : frame(ui) {}

        std::shared_ptr<pin_input> pin_board::addInput(math::vec2i at, math::vec2i size)
        {
            auto pin = std::make_shared<pin_input>(this, mom);
            pin->move(at);
            pin->setSize(size);
            return pin;
        }

        std::shared_ptr<pin_output> pin_board::addOutput(math::vec2i at, math::vec2i size)
        {
            auto pin = std::make_shared<pin_output>(this, mom);
            pin->move(at);
            pin->setSize(size);
            return pin;
        }

        void pin_board::render() noexcept
        {
            if(!show)
                return;
            if(mom->getTheme())
                mom->getTheme()->drawFrame(this);
            auto d = mom->getDrawManager();
            d->pushScissor(box.grow(1));
            for(auto &c : child)
                if(c && c->getType() != IGT_WINDOW)
                    c->render();
            if(mom->getTheme())
                d->setActiveMaterial(mom->getTheme()->getSolidMaterial());
            for(auto *in : inputs)
            {
                if(!in || !in->isVisible() || !in->getLink() || !in->getLink()->isVisible())
                    continue;
                drawSpline(in->getLink()->getBoundingBox().getCenter(), in->getBoundingBox().getCenter());
            }
            for(auto *out : outputs)
            {
                if(!out || !out->isVisible() || !out->isOnSelection())
                    continue;
                auto tex = out->getTexture();
                if(tex)
                    d->drawTextureScale(tex.get(), cursor - math::vec2i(8, 8), {0, 0, 0}, {16, 16, 1}, {1.f, 1.f}, {255, 255, 255, 255});
                drawSpline(out->getBoundingBox().getCenter(), cursor);
            }
            for(auto &c : child)
                if(c && c->getType() == IGT_WINDOW)
                    c->render();
            d->popScissor();
        }

        void pin_board::drawSpline(math::vec2i from, math::vec2i to)
        {
            auto d = mom->getDrawManager();
            math::vec2i last = from;
            const float pi = 3.14159265f;
            for(float x = 0.f; x < 1.f; x += 0.13f)
            {
                float k = (1.f - std::cos(x * pi)) * 0.5f;
                math::vec2i spline;
                spline.y = (s32)(from.y * (1.f - k) + to.y * k);
                spline.x = (s32)(from.x + x * (to.x - from.x));
                d->drawLine(spline, last, {255, 255, 255, 255});
                last = spline;
            }
            d->drawLine(last, to, {255, 255, 255, 255});
        }
    }
}
