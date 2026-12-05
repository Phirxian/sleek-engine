#version 430 core
#extension GL_ARB_separate_shader_objects : enable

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

void main()
{
    color = texture(base, uv).rgba;
}
