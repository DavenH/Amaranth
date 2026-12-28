#version 440
#extension GL_GOOGLE_include_directive : require

layout(location = 0) in vec2 surfaceTextureCoordinate;
layout(location = 0) out vec4 fragColor;
layout(binding = 1) uniform sampler2D scalarTexture;
layout(binding = 2) uniform sampler2D scalarPaletteTexture;

#include "scalarsurface_uniforms.glsl"

#define SCALAR_SURFACE_SAMPLE texture
#include "../../lib/src/UI/Presentation/shaders/scalar_surface_body.glsl"

void main() {
    vec4 straight = scalarSurfaceColour(surfaceTextureCoordinate);
    fragColor = vec4(straight.rgb * straight.a, straight.a) * qt_Opacity;
}
