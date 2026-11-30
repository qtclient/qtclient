#version 440
// World-map sprite blit (CIP :/shaders/simple.vert). Baked to GLSL ES 300 for WebGL2.

layout(location = 0) in vec4 aVertex;
layout(location = 1) in vec2 aTexCoord;

layout(location = 0) out vec2 vTexCoord;

layout(std140, binding = 0) uniform UniformBufferObject {
    mat4 qt_Matrix;
    float qt_Opacity;
} ubo;

void main()
{
    gl_Position = ubo.qt_Matrix * aVertex;
    vTexCoord = aTexCoord;
}
