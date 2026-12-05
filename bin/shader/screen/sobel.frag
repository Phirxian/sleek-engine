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

vec4 sobel(sampler2D tex)
{
    vec2 inverse_resolution = 1.0/resolution;

    vec3 rgbN = textureOffset(tex, uv, ivec2(-1,  0)).xyz;
    vec3 rgbS = textureOffset(tex, uv, ivec2( 1,  0)).xyz;
    vec3 rgbW = textureOffset(tex, uv, ivec2( 0,  1)).xyz;
    vec3 rgbE = textureOffset(tex, uv, ivec2( 0, -1)).xyz;

    vec3 rgbNW = textureOffset(tex, uv, ivec2(-1,  1)).xyz;
    vec3 rgbNE = textureOffset(tex, uv, ivec2( 1,  1)).xyz;
    vec3 rgbSW = textureOffset(tex, uv, ivec2(-1, -1)).xyz;
    vec3 rgbSE = textureOffset(tex, uv, ivec2( 1, -1)).xyz;

    vec3 Gy = 2*rgbW + rgbNE + rgbNW - 2*rgbE - rgbSW - rgbSE;
    vec3 Gx = 2*rgbS + rgbNE + rgbSE - 2*rgbN - rgbNW - rgbSW;

    return vec4(sqrt(Gx*Gx+Gy*Gy),1.0);
}

void main()
{
    color = texture(base,  uv.xy);
    color = color * (1+sobel(base));
}
