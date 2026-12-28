#version 440
#extension GL_GOOGLE_include_directive : require

layout(location = 0) in vec2 vertex;
layout(location = 1) in vec2 texCoord;
layout(location = 0) out vec2 surfaceTextureCoordinate;

#include "scalarsurface_uniforms.glsl"

void main() {
    gl_Position = qt_Matrix * vec4(vertex, 0.0, 1.0);
    surfaceTextureCoordinate = texCoord;
}
