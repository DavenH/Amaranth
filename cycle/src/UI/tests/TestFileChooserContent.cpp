#include <catch2/catch_test_macros.hpp>

#include "../CycleGraphicsUtils.h"
#include "../Dialogs/FileChooserContent.h"

TEST_CASE("Save Preset shades the details panel and keeps the file list dark", "[cycle][ui][preset]") {
    juce::ScopedJuceInitialiser_GUI gui;
    CycleGraphicsUtils graphics(nullptr);
    juce::FileBrowserComponent browser(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                       juce::File::getCurrentWorkingDirectory(), nullptr, nullptr);
    ContentComponent content("Save Preset", {}, browser, graphics);
    content.setSize(600, 500);

    juce::Image background(juce::Image::RGB, content.getWidth(), content.getHeight(), true);
    juce::Graphics g(background);
    content.paint(g);

    const int y = browser.getBottom() + 4;
    const auto centre = background.getPixelAt(content.getWidth() / 2, y);
    const auto edge = background.getPixelAt(12, y);
    const auto list = background.getPixelAt(browser.getBounds().getCentreX(), browser.getBounds().getCentreY());
    CHECK(centre.getBrightness() > edge.getBrightness());
    CHECK(edge.getBrightness() > list.getBrightness());
}
