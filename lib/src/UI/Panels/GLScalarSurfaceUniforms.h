#pragma once

#include <array>

#include "JuceHeader.h"

#include "../Presentation/ScalarSurfacePresentation.h"

namespace ScalarSurfaceUniforms {

namespace gl = juce::gl;

inline void setColour(unsigned int program, const char* name, const std::array<float, 3>& colour) {
    gl::glUniform3fv(gl::glGetUniformLocation(program, name), 1, colour.data());
}

inline void setFloat(unsigned int program, const char* name, float value) {
    gl::glUniform1f(gl::glGetUniformLocation(program, name), value);
}

inline void setPalette(unsigned int program, const ScalarSurfaceMaterial& material) {
    const auto colours = ScalarSurfacePresentation::colourUniforms(material);
    setColour(program, "negativeAnchor", colours.negativeAnchor);
    setColour(program, "neutralAnchor", colours.neutralAnchor);
    setColour(program, "positiveAnchor", colours.positiveAnchor);
    setColour(program, "negativePearlTint", colours.negativePearlTint);
    setColour(program, "neutralPearlTint", colours.neutralPearlTint);
    setColour(program, "positivePearlTint", colours.positivePearlTint);
    setColour(program, "negativeEdgeTint", colours.negativeEdgeTint);
    setColour(program, "positiveEdgeTint", colours.positiveEdgeTint);
    gl::glUniform3fv(
            gl::glGetUniformLocation(program, "directionalDetailColours[0]"),
            (int) material.directionalDetailColours.size(),
            colours.directionalDetailColours.data());
    gl::glUniform3fv(
            gl::glGetUniformLocation(program, "signedPalette[0]"),
            ScalarSurfaceMaterial::signedPaletteStopCount,
            colours.signedPalette.data());
    gl::glUniform1fv(
            gl::glGetUniformLocation(program, "signedPalettePositions[0]"),
            ScalarSurfaceMaterial::signedPaletteStopCount,
            colours.signedPalettePositions.data());
}

inline void setSampling(unsigned int program, const ScalarSurfacePresentation::Sampling& sampling) {
    gl::glUniform2fv(gl::glGetUniformLocation(program, "textureStep"), 1, sampling.textureStep.data());
    gl::glUniform2fv(gl::glGetUniformLocation(program, "textureToDomainScale"), 1, sampling.textureToDomainScale.data());
    gl::glUniform2fv(gl::glGetUniformLocation(program, "detailBoundaryStart"), 1, sampling.detailBoundaryStart.data());
    gl::glUniform2fv(gl::glGetUniformLocation(program, "detailBoundaryEnd"), 1, sampling.detailBoundaryEnd.data());
}

inline void setLighting(unsigned int program, const ScalarSurfaceMaterial& material, float aspect) {
    gl::glUniform3f(
            gl::glGetUniformLocation(program, "lightDirection"),
            material.lightX,
            material.lightY,
            material.lightZ);

    setFloat(program, "surfaceAspectRatio", aspect);
    setFloat(program, "reliefScale", material.reliefScale);
    setFloat(program, "ambientStrength", material.ambientStrength);
    setFloat(program, "diffuseStrength", material.diffuseStrength);
    setFloat(program, "specularStrength", material.specularStrength);
    setFloat(program, "pearlTintStrength", material.pearlTintStrength);
    setFloat(program, "obscuranceStrength", material.obscuranceStrength);
    setFloat(program, "obscuranceScale", material.obscuranceScale);
    setFloat(program, "exposureStrength", material.exposureStrength);
    setFloat(program, "exposureScale", material.exposureScale);
    setFloat(program, "exposureBias", material.exposureBias);
    setFloat(program, "detailReliefScale", material.detailReliefScale);
    setFloat(program, "embossLimit", material.embossLimit);
    setFloat(program, "embossStrength", material.embossStrength);
    setFloat(program, "detailGradientKnee", material.detailGradientKnee);
    setFloat(program, "detailEnergyKnee", material.detailEnergyKnee);
    setFloat(program, "edgeTintStrength", material.edgeTintStrength);
    setFloat(program, "neutralAccentWidth", material.neutralAccentWidth);
    setFloat(program, "shadedSlopeScale", material.shadedSlopeScale);
    setFloat(program, "shadedHighlightStrength", material.shadedHighlightStrength);
    setFloat(program, "shadedShadowStrength", material.shadedShadowStrength);
    gl::glUniform4fv(
            gl::glGetUniformLocation(program, "hillshadeWeights"),
            1,
            material.hillshadeWeights.data());
    gl::glUniform3fv(
            gl::glGetUniformLocation(program, "obscuranceBiases"),
            1,
            material.obscuranceBiases.data());
}

}
