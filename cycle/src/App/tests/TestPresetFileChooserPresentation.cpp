#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/FileBrowserPresentation.h>
#include <UI/Presentation/PresetFileChooserPresentation.h>

TEST_CASE("Original preset Save form retains browser metadata and bottom action regions",
          "[cycle][preset-file-chooser][presentation][layout]") {
    const auto frame = PresetFileChooserPresentation::frame(600, 500, 50.3f);
    REQUIRE(frame.header == juce::Rectangle<int>(6, 6, 588, 50));
    REQUIRE(frame.browser == juce::Rectangle<int>(0, 60, 600, 194));
    REQUIRE(frame.browserBackground == juce::Rectangle<int>(8, 90, 584, 134));
    REQUIRE(frame.detailsTitle == juce::Rectangle<int>(0, 274, 600, 30));
    REQUIRE(frame.editors == std::array<juce::Rectangle<int>, 4> {{
        { 190, 304, 220, 26 }, { 190, 334, 220, 26 }, { 190, 364, 220, 26 }, { 190, 394, 220, 26 }
    }});
    REQUIRE(frame.accept == juce::Rectangle<int>(348, 464, 110, 26));
    REQUIRE(frame.cancel == juce::Rectangle<int>(474, 464, 110, 26));
    REQUIRE(frame.newFolder == juce::Rectangle<int>(16, 464, 110, 26));
    for (std::size_t index = 0; index < frame.labels.size(); ++index) {
        REQUIRE(frame.labels[index].getRight() == frame.editors[index].getX());
        REQUIRE(frame.labels[index].getY() == frame.editors[index].getY());
        REQUIRE(frame.labels[index].getHeight() == frame.editors[index].getHeight());
        REQUIRE(frame.labels[index].getWidth() > 0);
    }
    const auto nextHeader = PresetFileChooserPresentation::frame(600, 500, 50.6f);
    REQUIRE(nextHeader.header.getHeight() == 50);
    REQUIRE(nextHeader.browser == juce::Rectangle<int>(0, 61, 600, 193));
    REQUIRE(nextHeader.editors == frame.editors);
    REQUIRE(nextHeader.accept == frame.accept);
}

TEST_CASE("Shared file browser retains the original active SDK layout with optional preview and list",
          "[cycle][preset-file-chooser][presentation][browser]") {
    const auto frame = FileBrowserPresentation::frame(600, 204);
    REQUIRE(frame.path == juce::Rectangle<int>(8, 4, 528, 22));
    REQUIRE(frame.up == juce::Rectangle<int>(542, 4, 50, 22));
    REQUIRE(frame.list == juce::Rectangle<int>(8, 30, 584, 144));
    REQUIRE(frame.filename == juce::Rectangle<int>(58, 178, 534, 22));
    const auto preview = FileBrowserPresentation::frame(600, 204, true, true);
    REQUIRE(preview.preview == juce::Rectangle<int>(398, 0, 194, 204));
    REQUIRE(preview.path == juce::Rectangle<int>(8, 4, 330, 22));
    REQUIRE(preview.list == juce::Rectangle<int>(8, 30, 386, 144));
    REQUIRE(preview.filename == juce::Rectangle<int>(58, 178, 336, 22));
    REQUIRE(FileBrowserPresentation::frame(600, 204, false).filename == juce::Rectangle<int>(58, 30, 534, 22));
    REQUIRE(FileBrowserPresentation::rowHeight == 22);
    REQUIRE(FileBrowserPresentation::listOutline == 1);
    REQUIRE(frame.fileLabel.getRight() == frame.filename.getX());
    REQUIRE(frame.fileLabel.getY() == frame.filename.getY());
    REQUIRE(frame.fileLabel.getHeight() == frame.filename.getHeight());
    REQUIRE(FileBrowserPresentation::goUpImageBounds(50, 22) == juce::Rectangle<float>(12, 5, 26, 12));
    REQUIRE(FileBrowserPresentation::goUpImageBounds(6, 6) == juce::Rectangle<float>(2, 2, 2, 2));
    REQUIRE(FileBrowserPresentation::goUpArrow().getBounds() == juce::Rectangle<float>(0, 0, 100, 100));
    REQUIRE(FileBrowserPresentation::goUpArrowInk() == juce::Colour::greyLevel(0.64f));
}

TEST_CASE("Original file rows retain directory colour alternation and the strict details column threshold",
          "[cycle][preset-file-chooser][presentation][rows]") {
    REQUIRE_FALSE(FileBrowserPresentation::row(450, 22, false, false, 0).columns);
    const auto wide = FileBrowserPresentation::row(451, 22, false, false, 0);
    REQUIRE(wide.columns);
    REQUIRE(wide.filename == juce::Rectangle<int>(15, 0, 301, 22));
    REQUIRE(wide.size == juce::Rectangle<int>(316, 0, 37, 22));
    REQUIRE(wide.date == juce::Rectangle<int>(361, 0, 82, 22));
    REQUIRE(wide.filenameHeight == 22 * 0.7f);
    REQUIRE_FALSE(FileBrowserPresentation::row(600, 22, true, false, 0).columns);
    const auto directory = FileBrowserPresentation::row(600, 22, true, false, 1);
    REQUIRE(directory.background.getColour(0) == juce::Colour::fromHSV(0.1f, 0.5f, 0.25f, 1));
    REQUIRE(directory.background.getColour(1) == juce::Colour::fromHSV(0.1f, 0.5f, 0.26f, 1));
    const auto selected = FileBrowserPresentation::row(600, 22, false, true, 1);
    REQUIRE(selected.background.getColour(0) == juce::Colour::greyLevel(0.3f));
    REQUIRE(selected.background.getColour(1) == juce::Colour::greyLevel(0.27f));
}
