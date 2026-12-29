#include <catch2/catch_test_macros.hpp>

#include <array>

#include "UI/WorkspaceSidebar.h"
#include "UI/LibrarySearchField.h"
#include "UI/SidebarTagCloud.h"

using namespace CycleV2;
using namespace juce;

namespace {

TEST_CASE("Canvas sidebar shortcuts select Curves and Presets",
        "[cycle-v2][sidebar][keyboard]") {
    REQUIRE(workspaceSidebarTabForShortcut(KeyPress('c'))
            == WorkspaceSidebarTab::Curves);
    REQUIRE(workspaceSidebarTabForShortcut(KeyPress('p'))
            == WorkspaceSidebarTab::Presets);
    REQUIRE_FALSE(workspaceSidebarTabForShortcut(KeyPress('r')).has_value());
    REQUIRE_FALSE(workspaceSidebarTabForShortcut(KeyPress(
            'p', ModifierKeys::commandModifier, 'p')).has_value());
}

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

Rectangle<float> targetBounds(
        const WorkspaceSidebar& browser,
        const String& id) {
    for (const auto& [targetId, bounds] : browser.pointerTargetsForAutomation()) {
        if (targetId == id) {
            return bounds;
        }
    }
    return {};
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

TEST_CASE("Nodes tab exposes palette hits while consuming empty sidebar space",
        "[cycle-v2][browser][sidebar][palette]") {
    ScopedJuceInitialiser_GUI gui;
    int requests {};
    WorkspaceSidebar browser([&] { ++requests; }, [] {}, [] {}, nullptr);
    browser.setBounds(0, 0, 290, 700);
    browser.nodePaletteHitTest = [](Point<int> point) {
        return Rectangle<int>(80, 80, 40, 40).contains(point);
    };
    REQUIRE_FALSE(targetBounds(browser, "workspace.sidebar.nodes").isEmpty());
    browser.setActiveTab(WorkspaceSidebarTab::Nodes);
    REQUIRE(browser.activeTab() == WorkspaceSidebarTab::Nodes);
    REQUIRE_FALSE(browser.hitTest(100, 100));
    REQUIRE(browser.hitTest(10, 300));
    REQUIRE(browser.hitTest(100, 20));
    REQUIRE(targetBounds(browser, "workspace.sidebar.search").isEmpty());
    browser.setActiveTab(WorkspaceSidebarTab::Presets);
    REQUIRE(requests == 1);
    REQUIRE(browser.activeTab() == WorkspaceSidebarTab::Nodes);
    REQUIRE_FALSE(browser.hitTest(100, 100));
    REQUIRE(targetBounds(browser, "workspace.sidebar.search").isEmpty());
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

TEST_CASE("Sidebar groups sound content before authoring objects with a content divider",
        "[cycle-v2][sidebar][layout]") {
    ScopedJuceInitialiser_GUI gui;
    WorkspaceSidebar browser([] {}, [] {}, [] {}, nullptr);
    browser.setSize(290, 600);
    const std::array<String, 5> ids {
        "workspace.sidebar.assets", "workspace.sidebar.presets", "workspace.sidebar.patterns",
        "workspace.sidebar.nodes", "workspace.sidebar.curves"
    };
    Component* previous = nullptr;
    for (const auto& id : ids) {
        auto* tab = browser.findChildWithID(id);
        REQUIRE(tab != nullptr);
        REQUIRE(tab->getHeight() == 46);
        if (previous != nullptr) {
            REQUIRE(tab->getX() - previous->getRight() == (id == "workspace.sidebar.nodes" ? 16 : 0));
        }
        previous = tab;
    }
    browser.setActiveTab(WorkspaceSidebarTab::Nodes);
    const auto image = browser.createComponentSnapshot(browser.getLocalBounds());
    REQUIRE(image.getPixelAt(100, 46).getAlpha() == 255);
}
