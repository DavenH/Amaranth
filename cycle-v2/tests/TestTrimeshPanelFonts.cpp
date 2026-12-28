#include <catch2/catch_test_macros.hpp>

#include <UI/MiscGraphics.h>

#include "Nodes/Trimesh/Panel/TrimeshPanelEnvironment.h"

TEST_CASE("Shared panel fonts shape visible guide and scale labels",
        "[cycle-v2][ui][trimesh][fonts]") {
    ScopedJuceInitialiser_GUI juce;
    CycleV2::TrimeshPanelEnvironment environment;
    auto& graphics = environment.getRepo().get<MiscGraphics>("MiscGraphics");

    for (const Font* font : { graphics.getSilkscreen(), graphics.getVerdana12(), graphics.getVerdana16() }) {
        REQUIRE(font != nullptr);
        REQUIRE(font->getTypefacePtr() != nullptr);

        GlyphArrangement glyphs;
        glyphs.addLineOfText(*font, "Guide 123 -0.5", 0.f, font->getAscent());
        REQUIRE(glyphs.getNumGlyphs() > 0);

        Path outline;
        glyphs.createPath(outline);
        REQUIRE_FALSE(outline.getBounds().isEmpty());
    }
}
