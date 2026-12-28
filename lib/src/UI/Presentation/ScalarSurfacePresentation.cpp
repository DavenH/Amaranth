#include <limits>
#include <utility>

#include <Binary/Gradients.h>

#include "ScalarSurfacePresentation.h"

namespace ScalarSurfacePresentation {
namespace {

bool validInput(const Input& input) {
    return !(input.columns < 2 || input.rows < 2 || input.values == nullptr
            || input.columns > std::numeric_limits<int>::max() / input.rows
            || input.valueCount < input.columns * input.rows || !(input.firstColumnX < input.lastColumnX));
}

std::array<float, 3> rgb(juce::Colour colour) {
    return { colour.getFloatRed(), colour.getFloatGreen(), colour.getFloatBlue() };
}

PalettePixels readPalettePixels() {
    const juce::Image magnitude = juce::PNGImageFormat::loadFrom(Gradients::burntalum_png, Gradients::burntalum_pngSize);
    const juce::Image blue = juce::PNGImageFormat::loadFrom(Gradients::blue_png, Gradients::blue_pngSize);
    if (!magnitude.isValid() || !blue.isValid() || magnitude.getWidth() != blue.getWidth()) {
        return {};
    }
    PalettePixels result;
    result.width = magnitude.getWidth();
    result.height = 2;
    result.rgba.resize(size_t(result.width) * 2 * 4);
    for (int row = 0; row < 2; ++row) {
        const auto& gradient = row == 0 ? magnitude : blue;
        for (int x = 0; x < result.width; ++x) {
            const auto colour = gradient.getPixelAt(x, 0);
            const size_t offset = (size_t(row) * size_t(result.width) + size_t(x)) * 4;
            result.rgba[offset] = colour.getRed();
            result.rgba[offset + 1] = colour.getGreen();
            result.rgba[offset + 2] = colour.getBlue();
            result.rgba[offset + 3] = 255;
        }
    }
    return result;
}

}

bool Recipe::isValid() const {
    return validInput(input());
}

Input Recipe::input() const {
    if (!values || values->size() > size_t(std::numeric_limits<int>::max())) {
        return {};
    }
    return { values->data(), int(values->size()), columns, rows, firstColumnX, lastColumnX,
             material, valueScale, valueOffset };
}

bool Prepared::isValid() const {
    return heights.isValid() && firstColumnX < lastColumnX;
}

bool Frame::isValid() const {
    return recipe != nullptr && recipe->isValid() && !bounds.isEmpty();
}

Recipe makeRecipe(std::shared_ptr<const std::vector<float>> values, const Input& facts) {
    Recipe result;
    result.values = std::move(values);
    result.columns = facts.columns;
    result.rows = facts.rows;
    result.firstColumnX = facts.firstColumnX;
    result.lastColumnX = facts.lastColumnX;
    result.material = facts.material;
    result.valueScale = facts.valueScale;
    result.valueOffset = facts.valueOffset;
    if (!result.isValid()) {
        return {};
    }
    result.colours = colourUniforms(result.material);
    return result;
}

Prepared prepare(const Input& input) {
    if (!validInput(input)) {
        return {};
    }
    Prepared result;
    result.heights = ScalarSurfaceMaterialEvaluator::createHeightScales(input.values, input.valueCount,
            input.columns, input.rows, input.material, input.valueScale, input.valueOffset);
    result.material = input.material;
    result.colours = colourUniforms(input.material);
    result.firstColumnX = input.firstColumnX;
    result.lastColumnX = input.lastColumnX;
    return result;
}

Frame project(std::shared_ptr<const Recipe> recipe, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    Frame result;
    if (recipe == nullptr || !recipe->isValid() || bounds.width <= 0 || bounds.height <= 0) {
        return result;
    }
    result.bounds = juce::Rectangle<float>::leftTopRightBottom(
            ViewportGeometry::scaleX(recipe->firstColumnX, bounds, zoom),
            ViewportGeometry::scaleY(1.f, bounds, zoom),
            ViewportGeometry::scaleX(recipe->lastColumnX, bounds, zoom),
            ViewportGeometry::scaleY(0.f, bounds, zoom));
    result.vertices = quad(result.bounds);
    result.sampling = sampling(recipe->columns, recipe->rows, recipe->material, result.bounds);
    result.recipe = std::move(recipe);
    return result;
}

std::array<Vertex, 4> quad(const juce::Rectangle<float>& bounds, float start, float end) {
    return {{ { bounds.getX(), bounds.getY(), 1.f, start },
              { bounds.getRight(), bounds.getY(), 1.f, end },
              { bounds.getRight(), bounds.getBottom(), 0.f, end },
              { bounds.getX(), bounds.getBottom(), 0.f, start } }};
}

Sampling sampling(int columns, int rows, const ScalarSurfaceMaterial& material, const juce::Rectangle<float>& bounds) {
    const int rowRadius = material.detailBlurRadius(rows);
    const int columnRadius = material.detailBlurRadius(columns);
    return { { 1.f / float(rows), 1.f / float(columns) },
             { float(rows) / float(juce::jmax(1, rows - 1)), float(columns) / float(juce::jmax(1, columns - 1)) },
             { (float(rowRadius) + 0.5f) / float(rows), (float(columnRadius) + 0.5f) / float(columns) },
             { (float(rowRadius) + 2.5f) / float(rows), (float(columnRadius) + 2.5f) / float(columns) },
             !bounds.isEmpty() ? bounds.getWidth() / bounds.getHeight()
                     : float(juce::jmax(1, columns - 1)) / float(juce::jmax(1, rows - 1)) };
}

ColourUniforms colourUniforms(const ScalarSurfaceMaterial& material) {
    ColourUniforms result;
    result.negativeAnchor = rgb(material.negativeAnchor);
    result.neutralAnchor = rgb(material.neutralAnchor);
    result.positiveAnchor = rgb(material.positiveAnchor);
    result.negativePearlTint = rgb(material.negativePearlTint);
    result.neutralPearlTint = rgb(material.neutralPearlTint);
    result.positivePearlTint = rgb(material.positivePearlTint);
    result.negativeEdgeTint = rgb(material.negativeEdgeTint);
    result.positiveEdgeTint = rgb(material.positiveEdgeTint);
    result.signedPalettePositions = material.signedPalettePositions;
    for (size_t index = 0; index < material.directionalDetailColours.size(); ++index) {
        const auto colour = rgb(material.directionalDetailColours[index]);
        for (size_t channel = 0; channel < colour.size(); ++channel) {
            result.directionalDetailColours[index * 3 + channel] = colour[channel];
        }
    }
    for (size_t index = 0; index < material.signedPaletteStops.size(); ++index) {
        const auto colour = rgb(material.signedPaletteStops[index]);
        for (size_t channel = 0; channel < colour.size(); ++channel) {
            result.signedPalette[index * 3 + channel] = colour[channel];
        }
    }
    return result;
}

const PalettePixels& palettePixels() {
    static const PalettePixels pixels = readPalettePixels();
    return pixels;
}

}
