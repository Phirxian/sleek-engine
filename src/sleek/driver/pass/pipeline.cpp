#include "pipeline.h"
#include <iostream>

namespace sleek
{
    namespace driver
    {
        static const char *quadVert = R"(#version 430
layout (location = 0) in vec3 iposition;
layout (location = 2) in vec2 icoord;
layout(location = 0) out vec2 uv;
void main()
{
    uv = icoord;
    gl_Position = vec4(iposition.xy, 0.0, 1.0);
}
)";

        static const char *copyFrag = R"(#version 430
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 FragColor;
uniform sampler2D layer0;
void main()
{
    FragColor = texture(layer0, uv);
    FragColor.a = 1.0;
}
)";

        //! Original gleffect::ssao / compareDepths. Depth is view.z / 15000.
        static const char *ssaoFrag = R"(#version 430
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 FragColor;
uniform sampler2D layer0;
uniform sampler2D gbufDepth;
uniform sampler2D gbufNormal;
uniform vec2 resolution;
uniform int SsaoIteration;

float readDepths(vec2 coord)
{
    return texture(gbufDepth, coord).r;
}

vec3 gbufferNormal(vec2 coord)
{
    return normalize(texture(gbufNormal, coord).xyz * 2.0 - 1.0);
}

float compareDepths(float depth1, vec2 coord)
{
    float depth2 = readDepths(coord);
    float neg = depth1 - depth2;
    float aoCap = clamp(1.0 - depth2 / 8.0, 0.45, 0.80);
    float aoMultiplier = 1000000000.0;
    float depthTolerance = 0.0010;
    float aorange = 1.0;
    float diff = sqrt(clamp(1.0 - neg / (aorange / gl_DepthRange.far), 0.0, 1.0));
    float ao = min(aoCap, max(0.0, neg - depthTolerance) * aoMultiplier) * diff;
    return ao * ao;
}

vec4 ssao(vec2 coord)
{
    float depth = readDepths(coord);
    vec3 normal = gbufferNormal(coord);
    vec2 basis = normalize(normal.xy + vec2(0.0001));
    vec2 tangent = vec2(-basis.y, basis.x);

    float spw = 1.0 / resolution.x / 2.0;
    float sph = 1.0 / resolution.y / 2.0;
    float pw = spw * (1.0 - depth);
    float ph = sph * (1.0 - depth);
    float ao = 0.0;
    float aoscale = 1.0;
    int iteration = SsaoIteration;

    ao += compareDepths(depth, coord + (basis + tangent) * vec2(pw, ph));
    ao += compareDepths(depth, coord + (-basis + tangent) * vec2(pw, ph));
    ao += compareDepths(depth, coord + (basis - tangent) * vec2(pw, ph));
    ao += compareDepths(depth, coord + (-basis - tangent) * vec2(pw, ph));

    for(int i = 1; i < iteration; ++i)
    {
        float tmp = 0.0;
        spw *= 2.0;
        sph *= 2.0;
        aoscale *= 1.2;
        pw = spw * max(0.3, 1.0 - depth);
        ph = sph * max(0.3, 1.0 - depth);

        tmp += compareDepths(depth, coord + basis * vec2(pw, ph));
        tmp += compareDepths(depth, coord - basis * vec2(pw, ph));
        tmp += compareDepths(depth, coord + tangent * vec2(ph, pw));
        tmp += compareDepths(depth, coord - tangent * vec2(ph, pw));

        tmp += compareDepths(depth, coord + (basis * 2.0 + tangent) * vec2(pw, ph));
        tmp += compareDepths(depth, coord + (-basis * 2.0 + tangent) * vec2(pw, ph));
        tmp += compareDepths(depth, coord + (basis * 2.0 - tangent) * vec2(pw, ph));
        tmp += compareDepths(depth, coord + (-basis * 2.0 - tangent) * vec2(pw, ph));

        tmp += compareDepths(depth, coord + (basis + tangent * 2.0) * vec2(pw, ph));
        tmp += compareDepths(depth, coord + (-basis + tangent * 2.0) * vec2(pw, ph));
        tmp += compareDepths(depth, coord + (basis - tangent * 2.0) * vec2(pw, ph));
        tmp += compareDepths(depth, coord + (-basis - tangent * 2.0) * vec2(pw, ph));

        ao += tmp / aoscale;
    }

    ao /= (iteration - 2) * 12.0 + 4.0;
    ao = 1.0 - ao;
    return vec4(ao, ao, ao, 1.0);
}

void main()
{
    FragColor = texture(layer0, uv) * ssao(uv);
    FragColor.a = 1.0;
}
)";

        pipeline::pipeline(context *context, driver *draw) noexcept
            : cx(context), dr(draw), background(0xFF2A3A3A)
        {
        }

        pipeline::~pipeline() noexcept
        {
        }

        std::shared_ptr<shader> pipeline::makeShader(const char *vert, const char *frag) noexcept
        {
            auto sh = cx->createShader();
            sh->attacheShader(shd_vert, vert, "main");
            sh->attacheShader(shd_frag, frag, "main");
            if(!sh->compileShader())
            {
                std::cerr << "pipeline shader failed\n";
                return nullptr;
            }
            sh->user[0] = this;
            sh->setCallback([](shader *s) noexcept {
                auto *self = static_cast<pipeline*>(s->user[0]);
                if(!self || !self->gbuffer || !self->colorSource)
                    return;
                auto vp = self->cx->getViewport();
                math::vec2f res((float)vp.x, (float)vp.y);
                s->setTexture("layer0", self->colorSource, 0);
                s->setTexture("gbufDepth", self->gbuffer->getTexture(GBUF_DEPTH), 1);
                s->setTexture("gbufNormal", self->gbuffer->getTexture(GBUF_NORMAL), 2);
                s->setVariable("resolution", res);
                s->setVariable("SsaoIteration", 3);
            });
            return sh;
        }

        void pipeline::ensure() noexcept
        {
            if(ok || !cx || !dr)
                return;
            auto vp = cx->getViewport();
            gbuffer = cx->createFBO(vp, {
                TXFMT_RGBA,
                TXFMT_RGBA_32F,
                TXFMT_RGBA
            }, true, false);
            scratch = cx->createFBO(vp, {TXFMT_RGBA}, false, false);
            if(!gbuffer || !scratch)
                return;
            gbuffer->setBackground(background);

            quad = std::make_shared<mesh>();
            quad->vertices = {
                {{-1.f, -1.f, 0.f}, {0.f, 0.f, 1.f}, {0.f, 0.f}, {255, 255, 255, 255}},
                {{ 1.f, -1.f, 0.f}, {0.f, 0.f, 1.f}, {1.f, 0.f}, {255, 255, 255, 255}},
                {{ 1.f,  1.f, 0.f}, {0.f, 0.f, 1.f}, {1.f, 1.f}, {255, 255, 255, 255}},
                {{-1.f,  1.f, 0.f}, {0.f, 0.f, 1.f}, {0.f, 1.f}, {255, 255, 255, 255}}
            };
            quad->indices = {{0u, 1u, 2u}, {0u, 2u, 3u}};
            cx->createVAO(quad.get(), VAO_STATIC, VAO_STATIC);

            mat = std::make_shared<material>();
            mat->setMode(rmd_polygon);
            mat->setFaceCulling(rfc_off);
            mat->setMaterialRender(rmt_hard);
            mat->depth_test = false;

            copy = makeShader(quadVert, copyFrag);
            ssao = makeShader(quadVert, ssaoFrag);
            ok = copy && ssao;
        }

        void pipeline::begin() noexcept
        {
            ensure();
            if(!ok)
                return;
            gbuffer->setBackground(background);
            gbuffer->bind(ECB_COLOR | ECB_DEPTH);
        }

        void pipeline::end() noexcept
        {
            if(ok)
                gbuffer->unbind();
        }

        void pipeline::draw(std::shared_ptr<shader> sh, identifier *color, fbo *target) noexcept
        {
            colorSource = color;
            if(target)
                target->bind(ECB_COLOR);
            mat->setShader(sh);
            dr->setActiveMaterial(mat);
            dr->drawMesh(quad.get(), {0.f, 0.f, 0.f});
            if(target)
                target->unbind();
        }

        void pipeline::render() noexcept
        {
            if(!ok)
                return;
            bool ao = (flags & EPP_SSAO) != 0;
            identifier *color = gbuffer->getTexture(GBUF_COLOR);
            if(ao)
            {
                draw(copy, color, scratch.get());
                draw(ssao, scratch->getTexture(0), nullptr);
            }
            else
                draw(copy, color, nullptr);
        }
    }
}
