#include <array>
#include <limits>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Binary/Gradients.h>
#include <UI/Panels/ScalarSurfaceProgram.h>
#include <UI/Presentation/ScalarSurfacePresentation.h>

namespace Scalar = ScalarSurfacePresentation;

TEST_CASE("Scalar publication owns the original clipped column-major four-channel heights", "[scalar-presentation][ownership]") {
    std::array<float, 6> values { -1.f, -0.25f, 0.f, 0.25f, 0.5f, 1.f };
    const auto original = values;
    auto result = Scalar::prepare({ values.data(), int(values.size()), 2, 3 });
    REQUIRE(result.isValid());
    REQUIRE(result.heights.columns == 2);
    REQUIRE(result.heights.rows == 3);
    REQUIRE(result.heights.packedValues.size() == 24);
    REQUIRE(result.material.palette == ScalarSurfacePalette::LegacyBlue);
    REQUIRE(result.material.relief == ScalarSurfaceRelief::None);
    REQUIRE(values == original);
    constexpr std::array<float, 6> expected { 0.f, 0.25f, 0.5f, 0.75f, 1.f, 1.f };
    for (size_t index = 0; index < expected.size(); ++index) {
        for (size_t scale = 0; scale < 4; ++scale) {
            REQUIRE(result.heights.packedValues[4 * index + scale] == expected[index]);
        }
    }
    values.fill(0.f);
    REQUIRE(result.heights.packedValues.back() == 1.f);
}

TEST_CASE("Scalar quad and sampling retain frozen original production-size and non-square geometry", "[scalar-presentation][geometry]") {
    struct SampleOwner {
        std::vector<float> values;
    };
    auto owner = std::make_shared<SampleOwner>();
    owner->values.resize(17 * 23);
    const std::weak_ptr<SampleOwner> retainedOwner = owner;
    std::shared_ptr<const std::vector<float>> values(owner, &owner->values);
    const auto* samples = values->data();
    auto recipe = std::make_shared<const Scalar::Recipe>(Scalar::makeRecipe(values, { nullptr, 0, 17, 23 }));
    REQUIRE(recipe->isValid());
    REQUIRE(recipe->input().values == samples);
    const ViewportGeometry::Bounds bounds { 499, 392, 3, 3, 3 };
    auto frame = Scalar::project(recipe, bounds, ZoomRect());
    REQUIRE(frame.isValid());
    REQUIRE(frame.recipe == recipe);
    REQUIRE(frame.bounds == juce::Rectangle<float>(3.f, 3.f, 493.f, 386.f));
    constexpr std::array<Scalar::Vertex, 4> expected {{
        { 3.f, 3.f, 1.f, 0.f }, { 496.f, 3.f, 1.f, 1.f },
        { 496.f, 389.f, 0.f, 1.f }, { 3.f, 389.f, 0.f, 0.f }
    }};
    for (size_t index = 0; index < expected.size(); ++index) {
        REQUIRE(frame.vertices[index].x == expected[index].x);
        REQUIRE(frame.vertices[index].y == expected[index].y);
        REQUIRE(frame.vertices[index].u == expected[index].u);
        REQUIRE(frame.vertices[index].v == expected[index].v);
    }
    REQUIRE(frame.sampling.textureStep == std::array<float, 2> { 1.f / 23, 1.f / 17 });
    REQUIRE(frame.sampling.textureToDomainScale == std::array<float, 2> { 23.f / 22, 17.f / 16 });
    REQUIRE(frame.sampling.detailBoundaryStart == std::array<float, 2> { 2.5f / 23, 2.5f / 17 });
    REQUIRE(frame.sampling.detailBoundaryEnd == std::array<float, 2> { 4.5f / 23, 4.5f / 17 });
    REQUIRE(frame.sampling.surfaceAspectRatio == 493.f / 386);
    auto zoomed = Scalar::project(recipe, bounds, ZoomRect(0.125f, 0.25f, 0.5f, 0.5f));
    REQUIRE(zoomed.bounds == juce::Rectangle<float>(-120.25f, -190.f, 986.f, 772.f));
    REQUIRE(zoomed.recipe == frame.recipe);
    REQUIRE(zoomed.recipe->input().values == samples);
    owner.reset();
    values.reset();
    recipe.reset();
    REQUIRE_FALSE(retainedOwner.expired());
    REQUIRE(frame.recipe->input().values == samples);
    frame = {};
    zoomed = {};
    REQUIRE(retainedOwner.expired());
}

TEST_CASE("Scalar presentation delegates every existing time style to the unchanged material evaluator", "[scalar-presentation][material]") {
    std::array<float, 5 * 7> values;
    Buffer<float>(values.data(), int(values.size())).ramp(-0.5f, 1.f / float(values.size() - 1));
    const auto original = values;
    const auto ownedValues = std::make_shared<const std::vector<float>>(values.begin(), values.end());
    for (int index = 0; index <= int(ScalarSurfaceTimeStyle::Bullion); ++index) {
        const auto material = ScalarSurfaceMaterial::forTimeStyle(ScalarSurfaceMaterial::timeSurfaceStyleFromIndex(index));
        const auto recipe = Scalar::makeRecipe(ownedValues, { nullptr, 0, 5, 7, 0.2f, 0.8f, material });
        REQUIRE(recipe.isValid());
        const auto prepared = Scalar::prepare(recipe.input());
        const auto expected = ScalarSurfaceMaterialEvaluator::createHeightScales(
                values.data(), int(values.size()), 5, 7, material, 1.f, 0.5f);
        CAPTURE(index);
        REQUIRE(prepared.isValid());
        if (ScalarSurfaceProgram::isProgram(material)) {
            // The unchanged IPP program evaluator can differ at SIMD-alignment
            // ULPs between allocations. Rendered original-GL parity stays byte-tight.
            const Buffer<float> actual(const_cast<float*>(prepared.heights.packedValues.data()), int(prepared.heights.packedValues.size()));
            const Buffer<float> reference(const_cast<float*>(expected.packedValues.data()), int(expected.packedValues.size()));
            REQUIRE(actual.normDiffL2(reference) <= 1.0e-6f);
        } else {
            REQUIRE(prepared.heights.packedValues == expected.packedValues);
        }
        REQUIRE(prepared.firstColumnX == 0.2f);
        REQUIRE(prepared.lastColumnX == 0.8f);
        REQUIRE(prepared.material.relief == material.relief);
        REQUIRE(recipe.colours.signedPalette == prepared.colours.signedPalette);
        REQUIRE(*ownedValues == std::vector<float>(original.begin(), original.end()));
        REQUIRE(values == original);
    }
}

TEST_CASE("Scalar palette publication preserves the original two nearest-filtered RGBA rows", "[scalar-presentation][palette]") {
    const auto& pixels = Scalar::palettePixels();
    REQUIRE(pixels.width == 512);
    REQUIRE(pixels.height == 2);
    REQUIRE(pixels.rgba.size() == 512 * 2 * 4);
    const std::array<juce::Image, 2> expected {
        juce::PNGImageFormat::loadFrom(Gradients::burntalum_png, Gradients::burntalum_pngSize),
        juce::PNGImageFormat::loadFrom(Gradients::blue_png, Gradients::blue_pngSize)
    };
    for (size_t row = 0; row < expected.size(); ++row) {
        for (int x = 0; x < pixels.width; ++x) {
            const auto colour = expected[row].getPixelAt(x, 0);
            const size_t offset = (row * size_t(pixels.width) + size_t(x)) * 4;
            REQUIRE(pixels.rgba[offset] == colour.getRed());
            REQUIRE(pixels.rgba[offset + 1] == colour.getGreen());
            REQUIRE(pixels.rgba[offset + 2] == colour.getBlue());
            REQUIRE(pixels.rgba[offset + 3] == 255);
        }
    }
    REQUIRE(&Scalar::palettePixels() == &pixels);
}

TEST_CASE("Scalar publication rejects absent and malformed rectangles without synthesizing heights", "[scalar-presentation][admission]") {
    std::array<float, 6> values {};
    REQUIRE_FALSE(Scalar::prepare({}).isValid());
    REQUIRE_FALSE(Scalar::prepare({ values.data(), 6, 1, 6 }).isValid());
    REQUIRE_FALSE(Scalar::prepare({ values.data(), 5, 2, 3 }).isValid());
    REQUIRE_FALSE(Scalar::prepare({ values.data(), 6, std::numeric_limits<int>::max(), 3 }).isValid());
    REQUIRE_FALSE(Scalar::prepare({ values.data(), 6, 2, 3, 0.8f, 0.2f }).isValid());
    const auto ownedValues = std::make_shared<const std::vector<float>>(values.begin(), values.end());
    REQUIRE_FALSE(Scalar::makeRecipe(nullptr, { values.data(), 6, 2, 3 }).isValid());
    REQUIRE_FALSE(Scalar::makeRecipe(ownedValues, { nullptr, 0, 1, 6 }).isValid());
    REQUIRE_FALSE(Scalar::makeRecipe(ownedValues, { nullptr, 8, 2, 4 }).isValid());
    REQUIRE_FALSE(Scalar::makeRecipe(ownedValues, { nullptr, 0, std::numeric_limits<int>::max(), 3 }).isValid());
    REQUIRE_FALSE(Scalar::makeRecipe(ownedValues, { nullptr, 0, 2, 3, 0.8f, 0.2f }).isValid());
    const auto recipe = std::make_shared<const Scalar::Recipe>(Scalar::makeRecipe(ownedValues, { nullptr, 0, 2, 3 }));
    REQUIRE_FALSE(Scalar::project(nullptr, { 100, 100 }, {}).isValid());
    REQUIRE_FALSE(Scalar::project(recipe, { 0, 100 }, {}).isValid());
}
