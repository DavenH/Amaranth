#version 440

layout(location = 0) in vec4 straightColour;
layout(location = 0) out vec4 fragmentColour;

layout(std140, binding = 0) uniform Uniforms {
    mat4 qt_Matrix;
    float qt_Opacity;
};

void main() {
    // C1 interpolates straight RGB and alpha independently. Premultiplication
    // belongs after interpolation, not in the vertex stream or vertex shader.
    fragmentColour = vec4(straightColour.rgb * straightColour.a, straightColour.a) * qt_Opacity;
}
