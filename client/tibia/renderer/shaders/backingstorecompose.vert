#version 440
// Qt Item layer / backing-store compose (:/qt-project.org/gui/painting/shaders/).
// Stock Qt qsbs omit GLSL ES 300; WebGL2 then fails the link every frame
// ("Fragment shader version does not match") and the world map stays black.

layout(location = 0) in vec3 position;
layout(location = 1) in vec2 texcoord;

layout(location = 0) out vec2 v_texcoord;

layout(std140, binding = 0) uniform buf {
    mat4 vertexTransform;
    mat3 textureTransform;
    float opacity;
    int textureSwizzle;
};

void main()
{
    v_texcoord = (textureTransform * vec3(texcoord, 1.0)).xy;
    gl_Position = vertexTransform * vec4(position, 1.0);
}
