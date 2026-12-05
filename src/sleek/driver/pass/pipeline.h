#pragma once

#include "../fbo.h"
#include "../mesh.h"
#include "../material.h"
#include "../context.h"
#include "../driver.h"

namespace sleek
{
    namespace driver
    {
        //! Same bits as the original screen-quad post process.
        enum PostProcess : u32
        {
            EPP_DEFAULT = 1u << 1,
            EPP_SSAO    = 1u << 10
        };

        //! Geometry target. Materials write these three outputs.
        //! 0 albedo
        //! 1 vec4(view.z / 15000, 0, 0, 1)   view space, OpenGL -Z forward
        //! 2 normal * 0.5 + 0.5
        enum GBufferSlot : int
        {
            GBUF_COLOR  = 0,
            GBUF_DEPTH  = 1,
            GBUF_NORMAL = 2
        };

        //! Geometry pass into a g-buffer, then a chain of fullscreen passes.
        class pipeline
        {
            public:
                pipeline(context *cx, driver *dr) noexcept;
                ~pipeline() noexcept;

                void setBackground(math::pixel c) noexcept { background = c; }
                void setFlags(u32 f) noexcept { flags = f; }
                u32 getFlags() const noexcept { return flags; }

                bool ready() const noexcept { return ok; }

                //! Bind the g-buffer. Draw the scene, then end() and render().
                void begin() noexcept;
                void end() noexcept;
                void render() noexcept;

            private:
                void ensure() noexcept;
                std::shared_ptr<shader> makeShader(const char *vert, const char *frag) noexcept;
                void draw(std::shared_ptr<shader> sh, identifier *color, fbo *target) noexcept;

                context *cx;
                driver *dr;
                math::pixel background;
                u32 flags = EPP_DEFAULT;
                bool ok = false;

                std::shared_ptr<fbo> gbuffer;
                std::shared_ptr<fbo> scratch;
                std::shared_ptr<mesh> quad;
                std::shared_ptr<material> mat;
                std::shared_ptr<shader> copy;
                std::shared_ptr<shader> ssao;
                identifier *colorSource = nullptr;
        };
    }
}
