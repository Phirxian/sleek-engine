#version 430 core

#ifdef VULKAN
layout(set = 0, binding = 1) uniform sampler2D base;
layout(set = 0, binding = 2) uniform sampler2D normal;
layout(set = 0, binding = 3) uniform sampler2D position;
layout(set = 0, binding = 4) uniform sampler2D last;
#else
uniform sampler2D base;
uniform sampler2D normal;
uniform sampler2D position;
uniform sampler2D last;
#endif

#ifdef VULKAN
layout(std140, set = 0, binding = 0) uniform Frame {
    layout(offset = 0) vec2 resolution;
    layout(offset = 8) float znear;
    layout(offset = 12) float zfar;
    layout(offset = 16) float steep;
};
#else
uniform vec2 resolution;
uniform float znear;
uniform float zfar;
#endif

layout(location = 0) in vec2 uv;

layout(location = 0) out vec4 color;

#define FXAA_REDUCE_MIN (1.0/256.0)
#define FXAA_REDUCE_MUL (1.0/32.0)
#define FXAA_SPAN_MAX 8.0

vec4 fxaa(sampler2D tex)
{
    vec2 inverse_resolution = 1.0/resolution;

    vec3 rgbNW = textureOffset(tex, uv, ivec2(-1,  1)).xyz;
    vec3 rgbNE = textureOffset(tex, uv, ivec2( 1,  1)).xyz;
    vec3 rgbSW = textureOffset(tex, uv, ivec2(-1, -1)).xyz;
    vec3 rgbSE = textureOffset(tex, uv, ivec2( 1, -1)).xyz;

    vec3 rgbM  = texture(tex,  uv.xy).xyz;
    vec3 luma = vec3(0.299, 0.587, 0.114);

    float lumaNW = dot(rgbNW, luma);
    float lumaNE = dot(rgbNE, luma);
    float lumaSW = dot(rgbSW, luma);
    float lumaSE = dot(rgbSE, luma);
    float lumaM  = dot(rgbM,  luma);

    float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
    float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));

    vec2 dir = vec2(-1,1) * (lumaNW + lumaSW - lumaNE - lumaSE);

    float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * (0.25 * FXAA_REDUCE_MUL),FXAA_REDUCE_MIN);
    float rcpDirMin = 1.0/(min(abs(dir.x), abs(dir.y)) + dirReduce);

    dir = inverse_resolution * min(
        vec2(FXAA_SPAN_MAX, FXAA_SPAN_MAX),
        max(vec2(-FXAA_SPAN_MAX, -FXAA_SPAN_MAX),dir * rcpDirMin)
    );

    vec3 rgbA = 0.25 * (
        texture(tex, uv.xy + dir * (1.0/3.0 - 0.5)).xyz +
        texture(tex, uv.xy + dir * (2.0/3.0 - 0.5)).xyz
    );

    vec3 rgbB = rgbA * 0.5 + 0.125 * (
        texture(tex, uv.xy + dir *  - 0.5).xyz +
        texture(tex, uv.xy + dir * 0.5).xyz
    );

    float lumaB = dot(rgbB, luma);

    if((lumaB < lumaMin) || (lumaB > lumaMax))
        return vec4(rgbA,1.0);
    else
        return vec4(rgbB,1.0);
}

void main()
{
    color = texture(last, uv).rgba;
    color *= fxaa(base);
}
