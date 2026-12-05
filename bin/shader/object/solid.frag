#version 430 core

layout(location = 0) in vec4 P;
layout(location = 1) in vec4 C;
layout(location = 2) in vec3 N;
layout(location = 3) in vec2 uv;

#ifdef VULKAN
layout(set = 0, binding = 1) uniform sampler2D base;
#else
uniform sampler2D base;
#endif

layout(location = 0) out vec4 color;
layout(location = 1) out vec3 normal;
layout(location = 2) out vec3 position;

void main()
{
    color = vec4((C * texture(base, uv)).rgb, 1.0);
    normal = normalize(N);
    position = vec3(P.xy / P.w * gl_FragCoord.z, gl_FragCoord.z);
}
