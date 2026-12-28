#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "../Panels/ScalarSurfaceMaterial.h"
#include "ViewportGeometry.h"

namespace ScalarSurfacePresentation {

struct ColourUniforms {
    std::array<float, 3> negativeAnchor;
    std::array<float, 3> neutralAnchor;
    std::array<float, 3> positiveAnchor;
    std::array<float, 3> negativePearlTint;
    std::array<float, 3> neutralPearlTint;
    std::array<float, 3> positivePearlTint;
    std::array<float, 3> negativeEdgeTint;
    std::array<float, 3> positiveEdgeTint;
    std::array<float, 9> directionalDetailColours;
    std::array<float, 27> signedPalette;
    std::array<float, 9> signedPalettePositions;
};

struct Sampling {
    std::array<float, 2> textureStep;
    std::array<float, 2> textureToDomainScale;
    std::array<float, 2> detailBoundaryStart;
    std::array<float, 2> detailBoundaryEnd;
    float surfaceAspectRatio {};
};

struct Vertex {
    float x {};
    float y {};
    float u {};
    float v {};
};

struct PalettePixels {
    std::vector<std::uint8_t> rgba;
    int width {};
    int height {};
};

// Borrowed only for prepare(). Columns must be
// rectangular, column-major and finite; ragged grids use the original strip path.
struct Input {
    const float* values {};
    int valueCount {};
    int columns {};
    int rows {};
    float firstColumnX {};
    float lastColumnX { 1.f };
    ScalarSurfaceMaterial material { ScalarSurfaceMaterial::blueDepth() };
    float valueScale { 1.f };
    float valueOffset { 0.5f };
};

// Immutable when published. An aliasing owner may retain canonical sample
// storage without copying it; input() borrows that storage only for evaluation.
struct Recipe {
    std::shared_ptr<const std::vector<float>> values;
    int columns {};
    int rows {};
    float firstColumnX {};
    float lastColumnX { 1.f };
    ScalarSurfaceMaterial material { ScalarSurfaceMaterial::blueDepth() };
    float valueScale { 1.f };
    float valueOffset { 0.5f };
    ColourUniforms colours;

    bool isValid() const;
    Input input() const;
};

// Owning publication. RGBA channels retain the evaluator's float heights or its
// precoloured program output, never an 8-bit normalized-colour approximation.
struct Prepared {
    ScalarSurfaceHeightScales heights;
    ScalarSurfaceMaterial material { ScalarSurfaceMaterial::blueDepth() };
    ColourUniforms colours;
    float firstColumnX {};
    float lastColumnX { 1.f };

    bool isValid() const;
};

struct Frame {
    std::shared_ptr<const Recipe> recipe;
    juce::Rectangle<float> bounds;
    std::array<Vertex, 4> vertices;
    Sampling sampling;

    bool isValid() const;
};

// Values/count come exclusively from the owner; only metadata is read from facts.
Recipe makeRecipe(std::shared_ptr<const std::vector<float>> values, const Input& facts);
Prepared prepare(const Input& input);
Frame project(std::shared_ptr<const Recipe> recipe, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom);

// Numeric recipes shared by the original GL submission and native Qt RHI adapter.
std::array<Vertex, 4> quad(const juce::Rectangle<float>& bounds, float start = 0.f, float end = 1.f);
Sampling sampling(int columns, int rows, const ScalarSurfaceMaterial& material, const juce::Rectangle<float>& bounds);
ColourUniforms colourUniforms(const ScalarSurfaceMaterial& material);
const PalettePixels& palettePixels();

}
