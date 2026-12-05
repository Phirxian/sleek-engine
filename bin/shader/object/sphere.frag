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

float atan2(in float y, in float x)
{
    float s = float(abs(x) > abs(y));
    return mix(3.14159265359/2.0 - atan(x,y), atan(y,x), s);
}

void main()
{
    float uvx = 0.5 - atan2(N.z, N.y) / 3.14159265359 / 2.0;
    float uvy = 0.5 - N.x * 0.5;

    color = C*texture(base, vec2(uvx, uvy));
    normal = vec4(normalize(N),1);

    position = vec4(P.xy / P.w * gl_FragCoord.z, gl_FragCoord.z, 1);
}
