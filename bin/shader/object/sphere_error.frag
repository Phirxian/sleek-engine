#version 430

layout(location = 3) in vec2 uv;
layout(location = 2) in vec3 N;
layout(location = 0) in vec4 P;
layout(location = 1) in vec4 C;

#ifdef VULKAN
layout(set = 0, binding = 1) uniform sampler2D base;
#else
uniform sampler2D base;
#endif

layout(location = 0) out vec4 color;
layout(location = 1) out vec4 normal;
layout(location = 2) out vec4 position;

void main()
{
    float render = 0.45;
    vec3 face = cross(dFdx(position), dFdy(position));
    
    float difference = length(position-face);
          difference = pow(difference + 1.0, 3.0) - 2.6;
          
    color = vec4(difference, 0.0, 0.0, 1.0);
}
