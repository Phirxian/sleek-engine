#version 430 core

uniform sampler2D base;
#ifdef VULKAN
layout(set = 0, binding = 5) uniform sampler2D redux;
#else
uniform sampler2D redux;
#endif
uniform sampler2D normal;
uniform sampler2D position;
uniform sampler2D last;

#ifdef VULKAN
layout(std140, set = 0, binding = 0) uniform Frame {
    layout(offset = 16) float steep;
};
#else
uniform float steep;
#endif

layout(location = 0) in vec2 uv;

layout(location = 0) out vec4 color;

void main()
{
    color = texture(position, uv, 0);
}
