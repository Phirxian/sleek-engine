#version 430 core
#extension GL_ARB_explicit_uniform_location : enable

uniform sampler2D base;
uniform sampler2D normal;
uniform sampler2D position;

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

vec4 LinearizeDepth()
{
    vec3 z = (2.0 * znear) / (zfar + znear - texture(position, uv*2).bbb * (zfar - znear));
    return vec4(z,1);	
}

void main()
{
    if(uv.x < 0.5)
    {
        if(uv.y < 0.5)
            color.rgb = LinearizeDepth().rgb;
        else
            color.rg = texture(position, uv*2).rg;
    }
    else
    {
        if(uv.y < 0.5)
            color.rgb = texture(base, uv*2).rgb;
        else
            color.rgb = texture(normal, uv*2).rgb;
    }
        
    color.a = 1;
}