#version 430

layout (location = 0) in vec3 iposition;
layout (location = 1) in vec3 inormal;
layout (location = 2) in vec2 icoord;
layout (location = 3) in vec4 icolor;

#ifdef VULKAN
layout(std140, set = 0, binding = 0) uniform Transform {
    layout(offset = 0) mat4 model;
    layout(offset = 64) mat4 view;
    layout(offset = 128) mat4 projection;
};
#else
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
#endif

layout(location = 0) out vec4 P;
layout(location = 1) out vec4 C;
layout(location = 2) out vec3 N;
layout(location = 3) out vec2 uv;
layout(location = 4) out float viewZ;

void main()
{
    N = mat3(transpose(inverse(model))) * inormal;
#ifdef VULKAN
    C = icolor;
#else
    C = icolor / 255.0f;
#endif
    uv = icoord;
    P = model * vec4(iposition, 1.0f);
    vec4 eye = view * P;
    viewZ = eye.z;
    gl_Position = projection * eye;
#ifdef VULKAN
    gl_Position.y = -gl_Position.y;
    gl_Position.z = (gl_Position.z + gl_Position.w) * 0.5;
#endif
}
