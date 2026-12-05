#pragma once

#include "frame.h"
#include "window.h"
#include "../../driver/texture.h"
#include <memory>
#include <vector>

namespace sleek
{
    namespace gui
    {
        class pin_board;
        class pin_output;

        class pin_input : public frame
        {
            public:
                pin_input(pin_board *board, Interface *ui);
                ~pin_input() override;
                void setTexture(std::shared_ptr<driver::texture> tex);
                void setLink(pin_output *out);
                pin_output *getLink() const { return link; }
                bool isHovered() const { return hovered; }
                bool manage(device::input *) noexcept override;
                void render() noexcept override;
            private:
                pin_board *board;
                pin_output *link = nullptr;
                std::shared_ptr<driver::texture> texture;
                bool hovered = false;
        };

        class pin_output : public frame
        {
            public:
                pin_output(pin_board *board, Interface *ui);
                ~pin_output() override;
                void setTexture(std::shared_ptr<driver::texture> tex);
                void setUserData(void *data) { user = data; }
                void *getUserData() const { return user; }
                std::shared_ptr<driver::texture> getTexture() const { return texture; }
                bool isOnSelection() const { return selected; }
                bool manage(device::input *) noexcept override;
                void render() noexcept override;
            private:
                friend class pin_board;
                pin_board *board;
                void *user = nullptr;
                std::shared_ptr<driver::texture> texture;
                bool selected = false;
        };

        class pin_board : public frame
        {
            public:
                explicit pin_board(Interface *ui);
                std::shared_ptr<pin_input> addInput(math::vec2i at, math::vec2i size);
                std::shared_ptr<pin_output> addOutput(math::vec2i at, math::vec2i size);
                void render() noexcept override;
                math::vec2i cursor;
                std::vector<pin_input*> inputs;
                std::vector<pin_output*> outputs;
            private:
                void drawSpline(math::vec2i from, math::vec2i to);
        };
    }
}
