#version 430

layout (location = 0) in vec3 iposition;
layout (location = 1) in vec3 inormal;
layout (location = 2) in vec2 icoord;
layout (location = 3) in vec4 icolor;

layout (location = 4) in vec4 iweight;
layout (location = 5) in uvec4 iboneid;

#ifdef VULKAN
layout(std140, set = 0, binding = 0) uniform Transform {
    layout(offset = 0) mat4 model;
    layout(offset = 64) mat4 view;
    layout(offset = 128) mat4 projection;
    layout(offset = 192) mat4 bones[32];
    layout(offset = 2240) mat4 offset;
};
#else
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

uniform mat4 bones[32];
uniform mat4 offset;
#endif

layout(location = 0) out vec4 P;
layout(location = 1) out vec4 C;
layout(location = 2) out vec3 N;
layout(location = 3) out vec2 uv;

mat4 build_animation_matrix()
{
    return bones[iboneid.x] * iweight.x
         + bones[iboneid.y] * iweight.y
         + bones[iboneid.z] * iweight.z
         + bones[iboneid.w] * iweight.w;
}

void main()
{
    mat4 transform = model * build_animation_matrix();

    N = normalize(transpose(inverse(mat3(transform))) * inormal);
    C = icolor/255.f;
    C = vec4(iweight.rgb, 1.0);
    uv = icoord;
    P = transform * vec4(iposition, 1.0f);

    gl_Position = projection * view * P;
#ifdef VULKAN
    gl_Position.y = -gl_Position.y;
    gl_Position.z = (gl_Position.z + gl_Position.w) * 0.5;
#endif
}
