#include <array>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/Vertex.h>

#include "../KeyboardInputHandler.h"
#include "../../UI/Presentation/CubeDisplayPresentation.h"
#include "../../UI/Presentation/MorphPanelPresentation.h"
#include "../../UI/Presentation/MorphSliderPresentation.h"
#include "../../UI/Presentation/WorkspaceShortcutPresentation.h"

namespace {

void requirePoint(juce::Point<float> point, float x, float y) {
    REQUIRE(point.x == Catch::Approx(x).margin(0.00002));
    REQUIRE(point.y == Catch::Approx(y).margin(0.00002));
}

std::array<CubeDisplayPresentation::Corner, 8> selectionCorners() {
    return {{ { 0.2f, 0.25f, 0.1f }, { 0.2f, 0.25f, 0.9f },
              { 0.2f, 0.75f, 0.1f }, { 0.2f, 0.75f, 0.9f },
              { 0.8f, 0.25f, 0.1f }, { 0.8f, 0.25f, 0.9f },
              { 0.8f, 0.75f, 0.1f }, { 0.8f, 0.75f, 0.9f } }};
}

}

TEST_CASE("Morph frontend layout retains original compact panel coordinates", "[cycle][morph][presentation]") {
    const auto layout = MorphPanelPresentation::layout(305, 145);
    const std::array<juce::Rectangle<int>, 4> sliders {{
        { 5, 18, 157, 17 }, { 5, 38, 157, 17 }, { 5, 58, 157, 17 }, { 5, 78, 157, 17 }
    }};
    const std::array<juce::Rectangle<int>, 3> callouts {{
        { 8, 115, 76, 25 }, { 116, 115, 76, 25 }, { 224, 115, 76, 25 }
    }};
    REQUIRE(layout.sliders == sliders);
    REQUIRE(layout.cube == juce::Rectangle<int>(175, -5, 135, 110));
    REQUIRE(layout.callouts == callouts);
    REQUIRE(layout.slidersArea == juce::Rectangle<int>(5, 18, 157, 57));
    REQUIRE(layout.rules[0].bounds == juce::Rectangle<int>(164, 38, 4, 17));
    REQUIRE(layout.rules[1].bounds == juce::Rectangle<int>(164, 18, 4, 17));
    REQUIRE(layout.rules[2].bounds == juce::Rectangle<int>(164, 58, 4, 17));
    REQUIRE(layout.positionTitle.baseline(73.2f) == juce::Point<int>(41, 13));
    REQUIRE(layout.calloutTitles[1].baseline(42) == juce::Point<int>(131, 110));
    REQUIRE(layout.backdrop.bounds == juce::Rectangle<int>(165, 0, 140, 120));
    REQUIRE(layout.backdrop.centre == juce::Point<float>(295, 0));
    REQUIRE(layout.backdrop.edge == juce::Point<float>(165, 0));

    // The centred range preserves the original odd-pixel remainder, not a forced 76px width.
    const auto wider = MorphPanelPresentation::layout(340, 146);
    REQUIRE(wider.sliders[0] == juce::Rectangle<int>(5, 18, 192, 17));
    REQUIRE(wider.cube == juce::Rectangle<int>(210, -5, 135, 111));
    REQUIRE(wider.callouts[1] == juce::Rectangle<int>(133, 116, 77, 25));
    REQUIRE(wider.calloutTitles[1].width == 72);
}

TEST_CASE("Morph depth mapping retains lower-only pointer constraint and float subtraction", "[cycle][morph][presentation]") {
    REQUIRE(MorphSliderPresentation::depthFromPointer(-25.f, 100.f, 0.25) == 0.25f);
    REQUIRE(MorphSliderPresentation::depthFromPointer(10.f, 100.f, 0.25) == 0.15f);
    REQUIRE(MorphSliderPresentation::depthFromPointer(150.f, 100.f, 0.125) == 1.375f);
    REQUIRE(MorphSliderPresentation::depthFromPointer(50.f, 100.f, 0.5) == 0.f);

    HSliderPresentation::Input input;
    input.width = 127;
    input.height = 17;
    input.value = 0.25;
    const auto horizontal = MorphSliderPresentation::overlay(input, 0.5f);
    REQUIRE(horizontal.bounds == juce::Rectangle<int>(33, 0, 62, 17));
    REQUIRE(horizontal.eyePosition == juce::Point<int>(52, -3));
    REQUIRE(MorphSliderPresentation::overlay(input, 0.f).bounds.isEmpty());
    input.width = 17;
    input.height = 127;
    input.horizontal = false;
    const auto vertical = MorphSliderPresentation::overlay(input, 0.5f);
    REQUIRE(vertical.bounds == juce::Rectangle<int>(0, 31, 17, 66));
    REQUIRE(vertical.eyePosition == juce::Point<int>(-3, 52));
}

TEST_CASE("Morph cube product retains projection face order and quirky radial endpoints", "[cycle][morph][presentation]") {
    CubeDisplayPresentation::Input input;
    input.width = 135;
    input.height = 110;
    const auto background = CubeDisplayPresentation::background(input.width, input.height);
    requirePoint(background[0].points[0], 13.40625f, 21.45f);
    requirePoint(background[0].points[1], 13.40625f, 69.7125f);
    requirePoint(background[0].points[2], 50.94375f, 91.1625f);
    requirePoint(background[0].points[3], 50.94375f, 42.9f);
    requirePoint(background[0].edge, 50.94375f, 50.94375f);
    REQUIRE(background[0].inner == juce::Colour::greyLevel(0.25f));
    REQUIRE(background[0].outer.getAlpha() == 0);

    const auto normal = CubeDisplayPresentation::foreground(input);
    REQUIRE_FALSE(normal.hasSelection);
    REQUIRE(normal.markerCount == 0);
    requirePoint(normal.cursor.getCentre(), 13.40625f, 69.7125f);
    requirePoint(normal.axes[0].from, 9.11625f, 18.76875f);
    requirePoint(normal.axes[1].to, 50.4075f, 95.4525f);
    REQUIRE(normal.axes[0].ink == juce::Colour(0.65f, 0.65f, 0.64f, 1.f));

    input.time = 0.5f;
    input.red = 0.5f;
    input.blue = 0.5f;
    requirePoint(CubeDisplayPresentation::foreground(input).cursor.getCentre(), 56.30625f, 48.2625f);
    input.corners = selectionCorners();
    input.selectedCorner = 2;
    input.linkTime = true;
    input.linkBlue = true;
    const auto selected = CubeDisplayPresentation::foreground(input);
    REQUIRE(selected.hasSelection);
    REQUIRE(selected.markerCount == 8);
    requirePoint(selected.markers[0].outer.getCentre(), 32.443125f, 67.03125f);
    requirePoint(selected.faces[0].points[1], 51.211875f, 77.75625f);
    requirePoint(selected.faces[0].centre, 51.211875f, 77.75625f);
    requirePoint(selected.faces[0].edge, 32.443125f, 32.443125f);
    REQUIRE(selected.markers[0].innerInk == juce::Colours::white);
    REQUIRE(selected.markers[2].innerInk == juce::Colours::red);
    REQUIRE(selected.markers[7].innerInk == juce::Colours::red);

    input.envelope = true;
    const auto envelope = CubeDisplayPresentation::foreground(input);
    REQUIRE(envelope.markerCount == 4);
    requirePoint(envelope.markers[0].outer.getCentre(), 22.790625f, 70.24875f);
    input.time = 0.f;
    REQUIRE(envelope.cursor == CubeDisplayPresentation::foreground(input).cursor);
    input.corners.reset();
    REQUIRE_FALSE(CubeDisplayPresentation::foreground(input).hasSelection);
}

TEST_CASE("Morph cube linked highlights retain all original corner families", "[cycle][morph][presentation]") {
    for (int links = 0; links < 8; ++links) {
        for (int selected = 0; selected < 8; ++selected) {
            const auto mask = CubeDisplayPresentation::linkedCorners(selected, (links & 4) != 0,
                                                                     (links & 2) != 0, (links & 1) != 0);
            for (int corner = 0; corner < 8; ++corner) {
                CAPTURE(links, selected, corner);
                REQUIRE(mask[corner] == (((corner ^ selected) & ~links) == 0));
            }
        }
    }
    const std::array<bool, 8> none {};
    REQUIRE(CubeDisplayPresentation::linkedCorners(-1, true, true, true) == none);
}

TEST_CASE("Original Morph command registration retains literal defaults and native policy matching",
          "[cycle][morph][presentation][morph-keyboard-registration]") {
    juce::ScopedJuceInitialiser_GUI events;
    KeyboardInputHandler keyboard(nullptr);
    juce::Array<juce::CommandID> available;
    keyboard.getAllCommands(available);
    auto& manager = keyboard.getCommandManager();
    struct Expected {
        juce::CommandID id;
        const char* label;
        const char* description;
        const char* category;
        std::array<int, 2> keys;
        int keyCount;
        int dimension;
        bool link;
    };
    // Independent literals from C1's former getCommandInfo switch. Do not build
    // this oracle by reading the shared descriptor that both frontends consume.
    const std::array<Expected, 6> expected {{
        { 0x2021, "Time dimension", "Use the time dimension.", "Morph", { '1', 0 }, 1, Vertex::Time, false },
        { 0x2022, "Red dimension", "Use the red dimension.", "Morph", { '2', 0 }, 1, Vertex::Red, false },
        { 0x2023, "Blue dimension", "Use the blue dimension.", "Morph", { '3', 0 }, 1, Vertex::Blue, false },
        { 0x201b, "Toggle yellow link", "Toggle yellow vertex linking.", "Edit", { 't', '7' }, 2, Vertex::Time, true },
        { 0x201c, "Toggle red link", "Toggle red vertex linking.", "Edit", { 'k', '8' }, 2, Vertex::Red, true },
        { 0x201d, "Toggle blue link", "Toggle blue vertex linking.", "Edit", { 'm', '9' }, 2, Vertex::Blue, true }
    }};
    for (const auto& command : expected) {
        CAPTURE(command.id);
        REQUIRE(available.contains(command.id));
        juce::ApplicationCommandInfo info(command.id);
        keyboard.getCommandInfo(command.id, info);
        REQUIRE(info.commandID == command.id);
        REQUIRE(info.shortName == command.label);
        REQUIRE(info.description == command.description);
        REQUIRE(info.categoryName == command.category);
        REQUIRE(info.flags == 0);
        REQUIRE(info.defaultKeypresses.size() == command.keyCount);
        for (int index = 0; index < command.keyCount; ++index) {
            REQUIRE(info.defaultKeypresses[index] == juce::KeyPress(command.keys[std::size_t(index)], {}, 0));
        }
        // Register only this owner-independent subset. init() and registration
        // of unrelated commands require the real instrument/interactor owners.
        manager.registerCommand(info);
    }
    auto* mappings = manager.getKeyMappings();
    REQUIRE(mappings != nullptr);
    mappings->resetToDefaultMappings();
    for (const auto& command : expected) {
        const auto* registered = manager.getCommandForID(command.id);
        REQUIRE(registered != nullptr);
        REQUIRE(mappings->getKeyPressesAssignedToCommand(command.id) == registered->defaultKeypresses);
        for (const auto& key : registered->defaultKeypresses) {
            REQUIRE(mappings->findCommandForKeyPress(key) == command.id);
            const auto* native = MorphPanelPresentation::policyShortcut(key);
            REQUIRE(native != nullptr);
            REQUIRE(native->dimension == command.dimension);
            REQUIRE(native->togglesLink == command.link);
            for (const int modifiers : { juce::ModifierKeys::ctrlModifier, juce::ModifierKeys::altModifier,
                                        juce::ModifierKeys::shiftModifier, juce::ModifierKeys::commandModifier }) {
                REQUIRE(MorphPanelPresentation::policyShortcut(juce::KeyPress(key.getKeyCode(), modifiers, 0)) == nullptr);
            }
        }
    }
    using WorkspaceAction = WorkspaceShortcutPresentation::Action;
    struct WorkspaceExpected {
        juce::CommandID id;
        const char* label;
        const char* description;
        const char* category;
        std::array<int, 2> keys;
        int keyCount;
        int modifiers;
        WorkspaceAction action;
    };
    // Independent original switch/command-ID literals, verified through actual registration.
    const WorkspaceExpected workspace[] {
        { 0x2024, "Toggle magnitude draw", "Toggle magnitude drawing mode.", "Graphics",
                { 'h', '/' }, 2, 0, WorkspaceAction::ToggleSpectrumDomain },
        { 0x2012, "Filter tab", "Show the filter tab.", "View",
                { 'f', 0 }, 1, juce::ModifierKeys::commandModifier, WorkspaceAction::ShowEffects },
        { 0x2013, "Resynthesis tab", "Show the resynthesis tab.", "View",
                { 'r', 0 }, 1, juce::ModifierKeys::commandModifier, WorkspaceAction::ShowWaveform },
        { 0x2016, "Additive mode", "Set additive spectrum mode.", "Spectrum",
                { '+', 0 }, 1, 0, WorkspaceAction::SetAdditiveMode },
        { 0x2017, "Filter mode", "Set filter spectrum mode.", "Spectrum",
                { '-', 0 }, 1, 0, WorkspaceAction::SetFilterMode }
    };
    for (const auto& command : workspace) {
        REQUIRE(available.contains(command.id));
        juce::ApplicationCommandInfo info(command.id);
        keyboard.getCommandInfo(command.id, info);
        REQUIRE(info.shortName == command.label);
        REQUIRE(info.description == command.description);
        REQUIRE(info.categoryName == command.category);
        REQUIRE(info.flags == 0);
        REQUIRE(info.defaultKeypresses.size() == command.keyCount);
        for (int index = 0; index < command.keyCount; ++index) {
            REQUIRE(info.defaultKeypresses[index] == juce::KeyPress(command.keys[std::size_t(index)],
                    juce::ModifierKeys(command.modifiers), 0));
        }
        manager.registerCommand(info);
    }
    mappings->resetToDefaultMappings();
    for (const auto& command : workspace) {
        const auto assigned = mappings->getKeyPressesAssignedToCommand(command.id);
        REQUIRE(assigned.size() == command.keyCount);
        for (const auto& key : assigned) {
            REQUIRE(mappings->findCommandForKeyPress(key) == command.id);
            const auto* native = WorkspaceShortcutPresentation::shortcut(key);
            REQUIRE(native != nullptr);
            REQUIRE(native->action == command.action);
            REQUIRE(WorkspaceShortcutPresentation::shortcut(juce::KeyPress(key.getKeyCode(),
                    juce::ModifierKeys(command.modifiers | juce::ModifierKeys::shiftModifier), 0)) == nullptr);
        }
    }
    for (const int key : { int('0'), int('4'), int('5'), int('6'), int('p'), int(' '), juce::KeyPress::leftKey }) {
        REQUIRE(MorphPanelPresentation::policyShortcut(juce::KeyPress(key, {}, 0)) == nullptr);
    }
}
