#version 440

layout(location = 0) in vec4 vertex;
layout(location = 1) in vec4 colour;
layout(location = 0) out vec4 straightColour;

layout(std140, binding = 0) uniform Uniforms {
    mat4 qt_Matrix;
    float qt_Opacity;
};

void main() {
    gl_Position = qt_Matrix * vertex;
    straightColour = colour;
}
