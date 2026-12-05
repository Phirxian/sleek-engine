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

vec4 blur(sampler2D tex, in vec2 direction)
{ 
  vec4 b = vec4(0.0);
  
  vec2 off1 = vec2(1.411764705882353) * direction;
  vec2 off2 = vec2(3.2941176470588234) * direction;
  vec2 off3 = vec2(5.176470588235294) * direction;
  
  b += texture(tex, uv) * 0.1964825501511404;
  b += texture(tex, uv + (off1 / resolution)) * 0.2969069646728344;
  b += texture(tex, uv - (off1 / resolution)) * 0.2969069646728344;
  b += texture(tex, uv + (off2 / resolution)) * 0.09447039785044732;
  b += texture(tex, uv - (off2 / resolution)) * 0.09447039785044732;
  b += texture(tex, uv + (off3 / resolution)) * 0.010381362401148057;
  b += texture(tex, uv - (off3 / resolution)) * 0.010381362401148057;
  
  return b;
}

void main()
{
    color = 0.35*blur(last,  vec2(1,0))
          + 0.35*blur(last,  vec2(0,1))
          + 0.15*blur(last,  vec2(2,0))
          + 0.15*blur(last,  vec2(0,2));
}
