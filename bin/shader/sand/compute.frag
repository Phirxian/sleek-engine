#version 430 core

#ifdef VULKAN
layout(set = 0, binding = 1) uniform sampler2D sandState;
#else
uniform sampler2D sandState;
#endif
#ifdef VULKAN
layout(std140, set = 0, binding = 0) uniform Frame {
    layout(offset = 0) vec2 resolution;
    layout(offset = 20) float time;
};
#else
uniform vec2 resolution;
uniform float time;
#endif

layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

// Material types
const float EMPTY = 0.0;
const float SAND = 1.0;
const float WALL = 255.0;

vec4 getSandState(vec2 coord)
{
    // Clamp to boundaries
    coord = clamp(coord, vec2(0.0), vec2(1.0));
    return texture(sandState, coord);
}

float getMaterialType(vec4 state)
{
    return state.r;
}

void main()
{
    vec2 pixelCoord = uv;
    vec2 pixelSize = 1.0 / resolution;
    
    vec4 current = getSandState(pixelCoord);
    float material = getMaterialType(current);
    
    // Walls stay as walls
    if(material == WALL)
    {
        color = current;
        return;
    }
    
    // Empty space stays empty (unless sand falls into it)
    if(material == EMPTY)
    {
        // Check if sand is falling from above (in texture coords, above means -y)
        vec2 above = pixelCoord + vec2(0.0, -pixelSize.y);
        vec4 aboveState = getSandState(above);
        float aboveMaterial = getMaterialType(aboveState);
        
        if(aboveMaterial == SAND)
        {
            // Sand falls into this empty space
            color = vec4(SAND, 0.0, 0.0, 255.0);
            return;
        }
        
        // Check diagonals for sand sliding from above
        vec2 aboveLeft = pixelCoord + vec2(-pixelSize.x, -pixelSize.y);
        vec2 aboveRight = pixelCoord + vec2(pixelSize.x, -pixelSize.y);
        
        vec4 leftState = getSandState(aboveLeft);
        vec4 rightState = getSandState(aboveRight);
        
        float leftMaterial = getMaterialType(leftState);
        float rightMaterial = getMaterialType(rightState);
        
        // Check if sand above can slide into this space
        vec2 leftBelow = aboveLeft + vec2(0.0, pixelSize.y);
        vec2 rightBelow = aboveRight + vec2(0.0, pixelSize.y);
        
        if(leftMaterial == SAND && getMaterialType(getSandState(leftBelow)) == EMPTY)
        {
            color = vec4(SAND, 0.0, 0.0, 255.0);
            return;
        }
        
        if(rightMaterial == SAND && getMaterialType(getSandState(rightBelow)) == EMPTY)
        {
            color = vec4(SAND, 0.0, 0.0, 255.0);
            return;
        }
        
        color = current;
        return;
    }
    
    // Sand behavior
    if(material == SAND)
    {
        // Check space below (in texture coords, below means +y)
        vec2 below = pixelCoord + vec2(0.0, pixelSize.y);
        vec4 belowState = getSandState(below);
        float belowMaterial = getMaterialType(belowState);
        
        if(belowMaterial == EMPTY)
        {
            // Fall down - this sand moves down, so this pixel becomes empty
            color = vec4(EMPTY, 0.0, 0.0, 0.0);
            return;
        }
        
        // Check if can slide diagonally down
        vec2 belowLeft = pixelCoord + vec2(-pixelSize.x, pixelSize.y);
        vec2 belowRight = pixelCoord + vec2(pixelSize.x, pixelSize.y);
        
        vec4 leftState = getSandState(belowLeft);
        vec4 rightState = getSandState(belowRight);
        
        float leftMaterial = getMaterialType(leftState);
        float rightMaterial = getMaterialType(rightState);
        
        // Use time for alternating direction to create more natural flow
        float dir = mod(time * 0.001, 2.0) < 1.0 ? -1.0 : 1.0;
        
        if(dir < 0.0 && leftMaterial == EMPTY)
        {
            // Slide left and down
            color = vec4(EMPTY, 0.0, 0.0, 0.0);
            return;
        }
        
        if(dir > 0.0 && rightMaterial == EMPTY)
        {
            // Slide right and down
            color = vec4(EMPTY, 0.0, 0.0, 0.0);
            return;
        }
        
        // Stay in place
        color = current;
        return;
    }
    
    // Default: keep current state
    color = current;
}

