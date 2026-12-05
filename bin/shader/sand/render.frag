#version 430 core

#ifdef VULKAN
layout(set = 0, binding = 1) uniform sampler2D sandState;
#else
uniform sampler2D sandState;
#endif
#ifdef VULKAN
layout(std140, set = 0, binding = 0) uniform Frame {
    layout(offset = 0) vec2 resolution;
};
#else
uniform vec2 resolution;
#endif

layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

// Material types
const float EMPTY = 0.0;
const float SAND = 1.0;
const float WALL = 255.0;

void main()
{
    vec4 state = texture(sandState, uv);
    float material = state.r;
    
    if(material == EMPTY)
    {
        // Empty space: dark background
        color = vec4(0.0, 0.0, 0.0, 1.0);
    }
    else if(material == SAND)
    {
        // Sand: yellow/orange color
        color = vec4(0.9, 0.8, 0.4, 1.0);
    }
    else if(material == WALL)
    {
        // Wall: gray color
        color = vec4(0.3, 0.3, 0.3, 1.0);
    }
    else
    {
        // Unknown material: red (for debugging)
        color = vec4(1.0, 0.0, 0.0, 1.0);
    }
}

