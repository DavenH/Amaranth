#include <catch2/catch_test_macros.hpp>

#include <array>

#include "UI/LibrarySearchField.h"
#include "UI/SidebarTagCloud.h"

using namespace CycleV2;
using namespace juce;

namespace {

bool clickTag(SidebarTagCloud& cloud, const String& tag, bool rightClick = true) {
    for (const auto& [id, bounds] : cloud.pointerTargetsForAutomation()) {
        if (id != "workspace.sidebar.tag." + tag.toLowerCase()) {
            continue;
        }
        const auto position = bounds.getCentre();
        const Time now = Time::getCurrentTime();
        const MouseEvent click(Desktop::getInstance().getMainMouseSource(),
                position, rightClick ? ModifierKeys::rightButtonModifier : ModifierKeys::leftButtonModifier,
                1.f, 0.f, 0.f, 0.f, 0.f, &cloud, &cloud,
                now, position, now, 1, false);
        cloud.mouseUp(click);
        return true;
    }
    return false;
}

}

TEST_CASE("Preset search fields reserve Space for playback when empty",
        "[cycle-v2][preset][browser][search][regression]") {
    ScopedJuceInitialiser_GUI juce;
    LibrarySearchField search("Search presets...");
    int playbackToggles {};
    search.setPlaybackToggleCallback([&] { ++playbackToggles; });

    REQUIRE(search.keyPressed(KeyPress(' ', ModifierKeys::noModifiers, ' ')));
    REQUIRE(search.getText().isEmpty());
    REQUIRE(playbackToggles == 1);

    search.setText("bass", false);
    search.setCaretPosition(search.getText().length());
    REQUIRE(search.keyPressed(KeyPress(' ', ModifierKeys::noModifiers, ' ')));
    REQUIRE(search.getText() == "bass ");
    REQUIRE(playbackToggles == 1);

    search.clear();
    REQUIRE(search.keyPressed(KeyPress(' ', ModifierKeys::noModifiers, ' ')));
    REQUIRE(search.getText().isEmpty());
    REQUIRE(playbackToggles == 2);

    search.setText("   ", false);
    REQUIRE(search.keyPressed(KeyPress(' ', ModifierKeys::noModifiers, ' ')));
    REQUIRE(search.getText().isEmpty());
    REQUIRE(playbackToggles == 3);

    search.insertTextAtCaret(" ");
    REQUIRE(search.getText().isEmpty());
    REQUIRE(playbackToggles == 4);

    search.setText("  ", false);
    search.insertTextAtCaret(" ");
    REQUIRE(search.getText().isEmpty());
    REQUIRE(playbackToggles == 5);

    search.setText("bass", false);
    search.setCaretPosition(search.getText().length());
    search.insertTextAtCaret(" ");
    REQUIRE(search.getText() == "bass ");
    REQUIRE(playbackToggles == 5);
}

TEST_CASE("Sidebar tag chips narrow results across selected tags",
        "[cycle-v2][preset][browser][tags]") {
    ScopedJuceInitialiser_GUI juce;
    SidebarTagCloud cloud;
    cloud.setBounds(0, 0, 240, 60);
    cloud.setTags({ "Bass", "Keys", "Pad" });
    int changes {};
    cloud.setChangeCallback([&] { ++changes; });

    REQUIRE(cloud.matches({ "Bass" }));
    REQUIRE(clickTag(cloud, "Bass"));
    REQUIRE(cloud.matches({ "Bass", "Acid" }));
    REQUIRE_FALSE(cloud.matches({ "Pad" }));
    REQUIRE(clickTag(cloud, "Pad"));
    REQUIRE(cloud.matches({ "Bass", "Pad" }));
    REQUIRE_FALSE(cloud.matches({ "Pad" }));
    REQUIRE_FALSE(cloud.matches({ "Bass" }));
    REQUIRE_FALSE(cloud.matches({ "Keys" }));
    REQUIRE(changes == 2);

    cloud.setTags({ "Bass", "Pad", "Texture" });
    REQUIRE(cloud.selectedTags().size() == 2);
    REQUIRE(clickTag(cloud, "Bass"));
    REQUIRE(clickTag(cloud, "Pad"));
    REQUIRE(cloud.matches({ "Keys" }));
}

TEST_CASE("Tag cloud paints distinct membership filter and combined colours",
        "[cycle-v2][preset][browser][sidebar][tag-edit]") {
    ScopedJuceInitialiser_GUI gui;
    SidebarTagCloud cloud;
    cloud.setBounds(0, 0, 290, 54);
    cloud.setTags({ "Bass", "Lead", "Pad" });
    cloud.setRecordTags({ "Bass", "Lead" });
    REQUIRE(clickTag(cloud, "Lead"));
    REQUIRE(clickTag(cloud, "Pad"));
    const auto rendered = cloud.createComponentSnapshot(cloud.getLocalBounds());
    for (const auto& [id, bounds] : cloud.pointerTargetsForAutomation()) {
        const auto tag = id.fromLastOccurrenceOf(".", false, false);
        REQUIRE(rendered.getPixelAt(roundToInt(bounds.getCentreX()), roundToInt(bounds.getY()))
                == cloud.tagAccent(tag));
    }
    const auto reviewPath = SystemStats::getEnvironmentVariable("CYCLE_TAG_CLOUD_REVIEW_PATH", {});
    if (reviewPath.isNotEmpty()) {
        FileOutputStream stream { File(reviewPath) };
        REQUIRE(stream.openedOk());
        REQUIRE(PNGImageFormat().writeImageToStream(rendered, stream));
    }
}
