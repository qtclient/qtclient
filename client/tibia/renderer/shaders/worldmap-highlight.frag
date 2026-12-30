#version 440
// Highlight overlay (CIP :/shaders/worldmap-highlight.frag). Baked to GLSL ES 300 for WebGL2.

layout(location = 0) in vec2 vTexCoord;
layout(location = 0) out vec4 outColor;

layout(std140, binding = 0) uniform UniformBufferObject {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 highlightColor;
} ubo;

layout(binding = 1) uniform sampler2D srcTexture;

void main()
{
    vec4 regularColor = texture(srcTexture, vTexCoord) * ubo.qt_Opacity;
    vec3 blended = mix(regularColor.xyz, ubo.highlightColor.xyz, vec3(ubo.highlightColor.w));
    vec4 blendedAndMasked = vec4(blended, 1.0) * regularColor.w;
    outColor = blendedAndMasked;
}
