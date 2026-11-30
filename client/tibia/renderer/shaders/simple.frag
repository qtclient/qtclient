#version 440
// World-map sprite blit (CIP :/shaders/simple.frag). Baked to GLSL ES 300 for WebGL2.

layout(location = 0) in vec2 vTexCoord;
layout(location = 0) out vec4 outColor;

layout(std140, binding = 0) uniform UniformBufferObject {
    mat4 qt_Matrix;
    float qt_Opacity;
} ubo;

layout(binding = 1) uniform sampler2D srcTexture;

void main()
{
    outColor = texture(srcTexture, vTexCoord) * ubo.qt_Opacity;
}
