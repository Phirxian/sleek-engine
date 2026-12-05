#include "spinbox.h"
#include "../interface.h"
#include <cwchar>

namespace sleek
{
    namespace gui
    {
        spinbox::spinbox(Interface *ui) noexcept : frame(ui)
        {
        }

        void spinbox::setRange(f32 a, f32 b) noexcept
        {
            lo = a;
            hi = b;
            setValue(value);
        }

        void spinbox::setStepSize(f32 s) noexcept
        {
            if(s != 0.f)
                step = s;
        }

        void spinbox::setDecimalPlaces(s32 n) noexcept
        {
            places = n < 0 ? 0 : n;
            refresh();
        }

        void spinbox::refresh() noexcept
        {
            if(editing)
                return;
            wchar_t buf[64];
            swprintf(buf, 64, L"%.*f", (int)places, (double)value);
            setText(buf);
        }

        bool spinbox::parseEdit(f32 &out) const noexcept
        {
            if(edit.empty())
                return false;
            wchar_t *end = nullptr;
            out = wcstof(edit.c_str(), &end);
            return end && end != edit.c_str() && *end == 0;
        }

        void spinbox::commit() noexcept
        {
            f32 parsed = value;
            if(parseEdit(parsed))
            {
                if(parsed < lo) parsed = lo;
                if(parsed > hi) parsed = hi;
                value = parsed;
            }
            editing = false;
            focused = false;
            refresh();
        }

        void spinbox::setValue(f32 v) noexcept
        {
            if(v < lo) v = lo;
            if(v > hi) v = hi;
            value = v;
            editing = false;
            focused = false;
            refresh();
        }

        void spinbox::regions(math::aabbox2di &field, math::aabbox2di &up, math::aabbox2di &down) const noexcept
        {
            auto a = box.getUpperLeft();
            auto b = box.getLowerRight();
            int span = b.y - a.y;
            int w = span > 4 ? span / 2 : 8;
            if(w > 16) w = 16;
            if(w < 8) w = 8;
            int mid = a.y + span / 2;
            up = {{b.x - w, a.y}, {b.x, mid}};
            down = {{b.x - w, mid}, {b.x, b.y}};
            field = {{a.x, a.y}, {b.x - w, b.y}};
        }

        bool spinbox::manage(device::input *e) noexcept
        {
            if(frame::manage(e))
                return true;

            math::aabbox2di field, up, down;
            regions(field, up, down);
            bool inside = box.intersect(e->mouse_pos);
            upHot = inside && up.intersect(e->mouse_pos);
            downHot = inside && down.intersect(e->mouse_pos);

            auto changed = [&](f32 next) {
                setValue(next);
                e->gui.called = this;
                e->gui.code = IET_EDITBOX_CHANGED;
                return true;
            };

            if(inside && e->mouse[device::MOUSE_WHEEL_UP])
                return changed(value + step);
            if(inside && e->mouse[device::MOUSE_WHEEL_DOWN])
                return changed(value - step);

            if(e->type == device::EVENT_MOUSSE_DOWN && e->mouse[device::MOUSE_LEFT])
            {
                if(!inside)
                {
                    if(focused)
                        commit();
                    return false;
                }
                if(upHot || downHot)
                {
                    f32 base = value;
                    if(focused)
                    {
                        f32 parsed;
                        if(parseEdit(parsed))
                            base = parsed;
                        editing = false;
                        focused = false;
                    }
                    return changed(base + (upHot ? step : -step));
                }
                focused = true;
                editing = true;
                edit = getText();
                e->gui.called = this;
                e->gui.code = IET_EDITBOX_CLICKED;
                return true;
            }

            if(!focused || e->type != device::EVENT_KEY_DOWN)
                return false;

            if(e->key[device::KEY_UP])
                return changed(value + step);
            if(e->key[device::KEY_DOWN])
                return changed(value - step);
            if(e->key[device::KEY_RETURN] || e->character == L'\r' || e->character == L'\n')
            {
                commit();
                e->gui.called = this;
                e->gui.code = IET_EDITBOX_CHANGED;
                return true;
            }
            if(e->key[device::KEY_ESCAPE])
            {
                editing = false;
                focused = false;
                refresh();
                return false;
            }

            wchar_t ch = e->character;
            if(e->key[device::KEY_BACK] || e->key[device::KEY_DELETE] || ch == 8 || ch == 127)
                ch = L'\b';
            if(!ch)
                return true;

            if(ch == L'\b')
            {
                if(!edit.empty())
                    edit.pop_back();
            }
            else if(ch >= L'0' && ch <= L'9')
                edit.push_back(ch);
            else if(ch == L'.' || ch == L',')
            {
                if(edit.find(L'.') != std::wstring::npos)
                    return true;
                edit.push_back(L'.');
            }
            else if(ch == L'-')
            {
                if(!edit.empty())
                    return true;
                edit.push_back(L'-');
            }
            else
                return true;

            setText(edit);
            f32 parsed;
            if(parseEdit(parsed))
            {
                if(parsed < lo) parsed = lo;
                if(parsed > hi) parsed = hi;
                value = parsed;
            }
            e->gui.called = this;
            e->gui.code = IET_EDITBOX_CHANGED;
            return true;
        }

        void spinbox::render() noexcept
        {
            if(!show || !mom)
                return;
            math::aabbox2di field, up, down;
            regions(field, up, down);

            auto draw = mom->getDrawManager();
            auto solid = mom->getTheme()->getSolidMaterial();
            auto line = mom->getTheme()->getLineMaterial();
            math::pixel bg(37, 45, 65, 220);
            math::pixel face(24, 28, 47, 255);
            math::pixel hot(24, 47, 45, 255);
            math::pixel edge(8, 8, 18, 255);
            math::pixel white(255, 255, 255, 255);

            draw->setActiveMaterial(solid);
            draw->drawCube(field, {0.f, 0.f, 0.f}, bg);
            draw->drawCube(up, {0.f, 0.f, 0.f}, upHot ? hot : face);
            draw->drawCube(down, {0.f, 0.f, 0.f}, downHot ? hot : face);
            draw->setActiveMaterial(line);
            f32 parsed = 0.f;
            bool draft = focused && !parseEdit(parsed);
            draw->drawCube(box, {0.f, 0.f, 0.f}, draft ? math::pixel(180, 120, 40, 255) : edge);

            auto arrow = [&](const math::aabbox2di &r, bool pointUp) {
                auto c = r.getCenter();
                int h = 3;
                math::vec2i tip{c.x, pointUp ? c.y - h : c.y + h};
                math::vec2i left{c.x - h, pointUp ? c.y + h : c.y - h};
                math::vec2i right{c.x + h, pointUp ? c.y + h : c.y - h};
                draw->drawLine(left, tip, white);
                draw->drawLine(tip, right, white);
                draw->drawLine(right, left, white);
            };
            arrow(up, true);
            arrow(down, false);

            if(auto tex = getFontCache())
            {
                auto at = field.getUpperLeft();
                int th = tex->getDimension().y;
                int top = (field.getSize().y - th) / 2;
                // The glyph sits on the top of its texture, so keep a few pixels under the border.
                if(top < 4)
                    top = 4;
                at.x += 6;
                at.y += top;
                draw->setActiveMaterial(mom->getTheme()->getAddMaterial());
                draw->drawTexture(tex.get(), at, {0.f, 0.f, 0.f}, {1.f, 1.f}, getTextColor());
                if(focused)
                {
                    int cx = at.x + tex->getDimension().x + 1;
                    draw->setActiveMaterial(line);
                    draw->drawLine({cx, at.y + 2}, {cx, at.y + th - 2}, white);
                }
            }
        }
    }
}
