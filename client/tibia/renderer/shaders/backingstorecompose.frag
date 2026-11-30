#version 440
// Qt Item layer / backing-store compose (:/qt-project.org/gui/painting/shaders/).
// Paired with backingstorecompose.vert — must bake GLSL ES 300 for WebGL2.

layout(location = 0) in vec2 v_texcoord;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 vertexTransform;
    mat3 textureTransform;
    float opacity;
    int textureSwizzle;
};

layout(binding = 1) uniform sampler2D textureSampler;

void main()
{
    vec4 tmpFragColor = texture(textureSampler, v_texcoord);
    tmpFragColor.w *= opacity;
    if (textureSwizzle == 0) {
        fragColor = tmpFragColor;
    } else if (textureSwizzle == 2) {
        fragColor = vec4(tmpFragColor.y, tmpFragColor.z, tmpFragColor.w, tmpFragColor.x);
    } else {
        fragColor = vec4(tmpFragColor.z, tmpFragColor.y, tmpFragColor.x, tmpFragColor.w);
    }
}
