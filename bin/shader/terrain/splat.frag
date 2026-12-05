#version 430 core

layout(location = 0) in vec4 P;
layout(location = 1) in vec4 C;
layout(location = 2) in vec3 N;
layout(location = 3) in vec2 uv;
layout(location = 4) in float viewZ;

#ifdef VULKAN
layout(set = 0, binding = 1) uniform sampler2D splat0;
layout(set = 0, binding = 2) uniform sampler2D splat1;
layout(set = 0, binding = 3) uniform sampler2D splat2;
layout(set = 0, binding = 4) uniform sampler2D sandTex;
layout(set = 0, binding = 5) uniform sampler2D groundTex;
layout(set = 0, binding = 6) uniform sampler2D dirtTex;
layout(set = 0, binding = 7) uniform sampler2D mossTex;
layout(set = 0, binding = 8) uniform sampler2D snowTex;
layout(set = 0, binding = 9) uniform sampler2D rockTex;
#define USE_SPLAT 1
#define USE_PHONG 1
#else
uniform sampler2D splat0;
uniform sampler2D splat1;
uniform sampler2D splat2;
uniform sampler2D sandTex;
uniform sampler2D groundTex;
uniform sampler2D dirtTex;
uniform sampler2D mossTex;
uniform sampler2D snowTex;
uniform sampler2D rockTex;
uniform int useSplat;
uniform int usePhong;
#define USE_SPLAT useSplat
#define USE_PHONG usePhong
#endif

layout(location = 0) out vec4 color;
layout(location = 1) out vec4 depth;
layout(location = 2) out vec4 normal;

void main()
{
    vec3 n = normalize(N);
    vec3 albedo = C.rgb;
    if(USE_SPLAT != 0)
    {
        vec4 ft = texture(splat1, uv);
        vec4 sc = texture(splat2, uv);
        vec2 coord = uv * 100.0;
        albedo = texture(sandTex, coord).rgb * ft.r
               + texture(groundTex, coord).rgb * ft.g
               + texture(dirtTex, coord).rgb * ft.b
               + texture(mossTex, coord).rgb * (1.0 - ft.a)
               + texture(snowTex, coord).rgb * sc.r;
        albedo /= 1.5;
        albedo += C.rgb;
    }
    color = vec4(albedo, 1.0);
    depth = vec4(viewZ / 15000.0, 0.0, 0.0, 1.0);
    normal = vec4(n * 0.5 + 0.5, 1.0);
}
