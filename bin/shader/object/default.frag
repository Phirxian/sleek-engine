#version 430 core

layout(location = 0) in vec4 P;
layout(location = 1) in vec4 C;
layout(location = 2) in vec3 N;
layout(location = 3) in vec2 uv;

layout(location = 0) out vec4 color;
layout(location = 1) out vec4 normal;
layout(location = 2) out vec4 position;

void main()
{
    color = C;
    normal = vec4(normalize(N),1);
    position = vec4(P.xy / P.w * gl_FragCoord.z, gl_FragCoord.z, 1);
}
