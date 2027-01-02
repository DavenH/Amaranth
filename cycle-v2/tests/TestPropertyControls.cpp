#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "Nodes/Envelope/Editor/EnvelopeMorphControls.h"
#include "UI/Editors/MorphKeyboardShortcuts.h"
#include "UI/Editors/MorphControlLayout.h"
#include "UI/Editors/MorphSpaceLayout.h"
#include "UI/Editors/PropertyControlLookAndFeel.h"
#include "UI/Editors/PropertyControls.h"
#include "UI/Editors/PropertySegmentedSelector.h"

using namespace CycleV2;
using namespace juce;

TEST_CASE("Property rail content does not double-inset its outer edge",
        "[cycle-v2][ui][property-controls][geometry]") {
    const Rectangle<int> content = propertyRailContentBounds({ 917, 44, 336, 422 });
    REQUIRE(content == Rectangle<int>(929, 56, 324, 398));
}

TEST_CASE("Property slider layout preserves useful travel or switches compact form",
        "[cycle-v2][ui][property-controls][geometry]") {
    const PropertySliderLayout ordinary = propertySliderLayout({ 0, 0, 312, 30 }, true);
    REQUIRE_FALSE(ordinary.compact);
    REQUIRE(ordinary.label == Rectangle<int>(0, 0, 88, 30));
    REQUIRE(ordinary.slider == Rectangle<int>(96, 0, 148, 30));
    REQUIRE(ordinary.value == Rectangle<int>(252, 0, 60, 30));
    REQUIRE(ordinary.usableTrackWidth() == PropertyControlMetrics::minimumUsableTrackWidth);
    REQUIRE_FALSE(ordinary.label.intersects(ordinary.slider));
    REQUIRE_FALSE(ordinary.slider.intersects(ordinary.value));

    const PropertySliderLayout compact = propertySliderLayout({ 0, 0, 240, 56 }, true);
    REQUIRE(compact.compact);
    REQUIRE(compact.label == Rectangle<int>(0, 0, 172, 18));
    REQUIRE(compact.value == Rectangle<int>(180, 0, 60, 18));
    REQUIRE(compact.slider == Rectangle<int>(0, 14, 240, 30));
    REQUIRE(compact.usableTrackWidth() == 232);
    REQUIRE(compact.track.getY() - (float) compact.label.getBottom() <= 10.f);
    REQUIRE_FALSE(compact.label.intersects(compact.value));
    REQUIRE_FALSE(compact.track.intersects(compact.value.toFloat()));
}

TEST_CASE("Keyboard focus presentation scopes a morph tuple before its icon",
        "[cycle-v2][ui][property-controls][keyboard]") {
    const Rectangle<float> row { 20.f, 30.f, 220.f, 36.f };
    const Rectangle<float> link { 190.f, 38.f, 20.f, 20.f };
    const Rectangle<float> outline = morphKeyboardFocusOutlineBounds(row, link);
    const Rectangle<float> icon = keyboardFocusIndicatorBounds(outline);
    const Rectangle<float> hitTarget = keyboardFocusIndicatorHitBounds(outline);

    REQUIRE(row.contains(outline));
    REQUIRE(outline.getX() == Catch::Approx(row.getX() + 1.f));
    REQUIRE(outline.getRight() == Catch::Approx(link.getRight() + 5.f));
    REQUIRE(outline.getY() - row.getY() == Catch::Approx(1.f));
    REQUIRE(row.getBottom() - outline.getBottom() == Catch::Approx(1.f));
    REQUIRE(icon.getX() - outline.getRight() == Catch::Approx(4.f));
    REQUIRE(icon.getCentreY() == Catch::Approx(outline.getCentreY()));
    REQUIRE(icon.getWidth() == Catch::Approx(18.f));
    REQUIRE(icon.getHeight() == Catch::Approx(13.f));
    REQUIRE(icon.getWidth() / icon.getHeight() == Catch::Approx(18.f / 13.f));
    REQUIRE(hitTarget.contains(icon));
    REQUIRE(hitTarget.getWidth() == Catch::Approx(24.f));
    REQUIRE(hitTarget.getHeight() == Catch::Approx(24.f));
    REQUIRE(morphKeyboardShortcutHelpText(true).startsWith("Y / R / B"));
    REQUIRE(morphKeyboardShortcutHelpText(false).startsWith("R / B"));
    REQUIRE(morphKeyboardShortcutHelpText(false).contains(
            "Shift + Left / Right"));
    REQUIRE(morphKeyboardShortcutHelpText(false).contains("Toggle pole lock"));

    const ModifierKeys shift(ModifierKeys::shiftModifier);
    REQUIRE(morphStepForKeyboardShortcut(
            KeyPress(KeyPress::leftKey, shift, 0)).value() == Catch::Approx(-0.2f));
    REQUIRE(morphStepForKeyboardShortcut(
            KeyPress(KeyPress::rightKey, shift, 0)).value() == Catch::Approx(0.2f));
    REQUIRE_FALSE(morphStepForKeyboardShortcut(
            KeyPress(KeyPress::upKey, shift, 0)).has_value());
    REQUIRE_FALSE(morphStepForKeyboardShortcut(
            KeyPress(KeyPress::downKey, shift, 0)).has_value());
}

TEST_CASE("Envelope morph focus groups the axis, slider and linked ends without covering the shortcut",
        "[cycle-v2][ui][property-controls][keyboard][geometry]") {
    const EnvelopeMorphControls controls;
    const Rectangle<float> area { 0.f, 0.f, 900.f, 310.f };

    for (int axis : { 1, 2 }) {
        const Rectangle<float> row = controls.morphRow(area, axis);
        const Rectangle<float> slider = controls.morphSliderBounds(area, axis);
        const Rectangle<float> axisButton = controls.axisBounds(area, axis);
        const Rectangle<float> link = controls.linkBounds(area, axis);
        const Rectangle<float> focus = controls.keyboardFocusBounds(area, axis);
        const auto icon = keyboardFocusIndicatorBounds(MorphControlLayout(area, 2).shortcutAnchor());

        REQUIRE(axisButton.getRight() < slider.getX());
        REQUIRE(slider.getRight() < link.getX());
        REQUIRE(focus.contains(axisButton));
        REQUIRE(focus.contains(slider));
        REQUIRE(focus.contains(link.getCentre()));
        REQUIRE(focus.getHeight() == Catch::Approx(row.getHeight() - 2.f));
        REQUIRE(icon.getBottom() < row.getY());
    }
    REQUIRE_FALSE(controls.keyboardFocusBounds(area, 1).intersects(controls.keyboardFocusBounds(area, 2)));
}

TEST_CASE("Morph links sit at the end of active rows in both mesh editors",
        "[cycle-v2][ui][property-controls][morph][axis-lock]") {
    for (const auto plane : { MorphDimensions::Plane::YellowRed, MorphDimensions::Plane::RedBlue }) {
        for (const float width : { 780.f, 1100.f }) {
            for (int count = 0; count <= 3; ++count) {
                const MorphControlLayout layout({ 0.f, 0.f, MorphControlLayout::width(width, count), 340.f }, count, plane);
                const MorphSpaceLayout space(layout.diagram(), layout.dimensions);
                if (count > 0) {
                    REQUIRE(layout.morph.getY() == layout.inspector.getY());
                    REQUIRE(layout.morph.getBottom() == layout.inspector.getBottom());
                    REQUIRE(layout.morph.contains(layout.dimensionsButton()));
                    REQUIRE_FALSE(layout.dimensionsButton().intersects(layout.diagram()));
                    REQUIRE_FALSE(layout.shortcutAnchor().intersects(layout.dimensionsButton()));
                }
                for (int axis = 0; axis < 3; ++axis) {
                    const auto target = layout.link(axis);
                    if (!layout.dimensions.active(MorphDimensions::axes[(size_t) axis])) {
                        REQUIRE(target.isEmpty());
                        continue;
                    }
                    REQUIRE(layout.morph.reduced(4.f).contains(layout.row(axis)));
                    REQUIRE_FALSE(layout.diagram().intersects(layout.row(axis)));
                    REQUIRE(layout.row(axis).contains(target));
                    REQUIRE(layout.diagram().contains(space.labels[(size_t) axis]));
                    REQUIRE(target.getWidth() >= 28.f);
                    REQUIRE(target.getHeight() >= 28.f);
                    REQUIRE(layout.axisButton(axis).getRight() < layout.rail(axis).getX());
                    REQUIRE(layout.rail(axis).getRight() < target.getX());
                    REQUIRE_FALSE(target.intersects(space.inputBounds()));
                }
            }
        }
    }
}

TEST_CASE("Property group labels establish scope without a surrounding box",
        "[cycle-v2][ui][property-controls][group-label]") {
    ScopedJuceInitialiser_GUI juce;
    const Rectangle<float> bounds { 10.f, 20.f, 180.f, 18.f };
    const PropertyGroupLabelLayout layout = propertyGroupLabelLayout(bounds, 42.f);

    REQUIRE(bounds.contains(layout.text));
    REQUIRE(bounds.contains(layout.leftRule));
    REQUIRE(bounds.contains(layout.rightRule));
    REQUIRE(layout.text.getCentreX() == Catch::Approx(bounds.getCentreX()));
    REQUIRE(layout.leftRule.getWidth() > 0.f);
    REQUIRE(layout.rightRule.getWidth() > 0.f);
    REQUIRE(layout.text.getX() - layout.leftRule.getRight()
            == Catch::Approx(PropertyControlMetrics::groupLabelTextGap));
    REQUIRE(layout.rightRule.getX() - layout.text.getRight()
            == Catch::Approx(PropertyControlMetrics::groupLabelTextGap));

    const PropertyGroupLabelLayout compact = propertyGroupLabelLayout(
            { 0.f, 0.f, 24.f, 10.f },
            15.f);
    REQUIRE(compact.leftRule.getWidth() >= 1.f);
    REQUIRE(compact.rightRule.getWidth() >= 1.f);

    Image image(Image::ARGB, 180, 18, true);
    Graphics graphics(image);
    paintPropertyGroupLabel(graphics, image.getBounds().toFloat(), "IR sample");
    int paintedPixels {};
    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            if (!image.getPixelAt(x, y).isTransparent()) {
                ++paintedPixels;
            }
        }
    }

    REQUIRE(paintedPixels > 100);
    REQUIRE(image.getPixelAt(0, 0).isTransparent());
    REQUIRE(image.getPixelAt(image.getWidth() - 1, image.getHeight() - 1).isTransparent());

    PropertyGroupLabel label("IR sample");
    label.setBounds(10, 20, 180, 18);
    const var automation = propertyGroupLabelAutomationState(label);
    REQUIRE(automation.getProperty("label", {}).toString() == "IR sample");
    REQUIRE((int) automation.getProperty("bounds", {}).getProperty("x", {}) == 10);
    REQUIRE((int) automation.getProperty("bounds", {}).getProperty("width", {}) == 180);
}

TEST_CASE("Segmented property controls round only the outside endcaps",
        "[cycle-v2][ui][property-controls][segmented][geometry]") {
    const Rectangle<float> bounds { 0.f, 0.f, 90.f, 30.f };
    const Path first = propertySegmentPath(bounds, 0, 3);
    const Path middle = propertySegmentPath(bounds, 1, 3);
    const Path last = propertySegmentPath(bounds, 2, 3);

    REQUIRE_FALSE(first.contains(0.5f, 0.5f));
    REQUIRE(first.contains(29.5f, 0.5f));
    REQUIRE(middle.contains(30.5f, 0.5f));
    REQUIRE(middle.contains(59.5f, 0.5f));
    REQUIRE(last.contains(60.5f, 0.5f));
    REQUIRE_FALSE(last.contains(89.5f, 0.5f));
}

TEST_CASE("Segmented property selector preserves contiguous equal hit targets",
        "[cycle-v2][ui][property-controls][segmented][interaction]") {
    ScopedJuceInitialiser_GUI juce;
    PropertySegmentedSelector selector({
            { "One", "1", "test.one", "One" },
            { "Two", "2", "test.two", "Two" },
            { "Four", "4", "test.four", "Four" },
            { "Eight", "8", "test.eight", "Eight" }
    });
    selector.setBounds(0, 0, 176, 30);
    selector.resized();

    int changes {};
    selector.onChange = [&](const String&) { ++changes; };
    selector.setSelectedValue("4", sendNotificationSync);

    REQUIRE(selector.selectedValue() == "4");
    REQUIRE(selector.selectedIndex() == 2);
    REQUIRE(changes == 1);
    for (int index = 0; index < 4; ++index) {
        REQUIRE(selector.optionBounds(index)
                == Rectangle<float>(44.f * index, 0.f, 44.f, 30.f));
    }
}

TEST_CASE("Segmented selector leaves Space available to canvas audition",
        "[cycle-v2][ui][property-controls][keyboard]") {
    ScopedJuceInitialiser_GUI juce;
    PropertySegmentedSelector selector({
            { "One", "1", "test.one", "One" },
            { "Two", "2", "test.two", "Two" }
    });
    selector.setSelectedValue("1", dontSendNotification);
    Component* segment = selector.findChildWithID("test.two");
    REQUIRE(segment != nullptr);
    REQUIRE_FALSE(segment->keyPressed(KeyPress(' ')));
    REQUIRE(selector.selectedValue() == "1");
}

TEST_CASE("Landmark tracks reserve centred endpoint-label space",
        "[cycle-v2][ui][property-controls][slider][landmarks]") {
    ScopedJuceInitialiser_GUI juce;
    PrecisionSlider slider;
    slider.setBounds(0, 0, 216, 30);
    slider.setRange(-2.0, 2.0, 1.0);
    slider.setTrackEndInset(15.f);

    const Rectangle<float> track = slider.visibleTrackBounds();
    REQUIRE(track.getX() == Catch::Approx(15.f));
    REQUIRE(track.getRight() == Catch::Approx(201.f));
    REQUIRE(propertySliderValuePosition(slider, -2.0)
            == Catch::Approx(track.getX()));
    REQUIRE(propertySliderValuePosition(slider, 2.0)
            == Catch::Approx(track.getRight()));
}

TEST_CASE("Property values use two significant figures without redundant decimals",
        "[cycle-v2][ui][property-controls][formatting]") {
    REQUIRE(formatPropertyReal(0.0) == "0");
    REQUIRE(formatPropertyReal(4.0) == "4");
    REQUIRE(formatPropertyReal(1.49) == "1.5");
    REQUIRE(formatPropertyReal(0.76562) == "0.77");
    REQUIRE(formatPropertyReal(0.05) == "0.05");
    REQUIRE(formatPropertyReal(-24.4) == "-24");
    REQUIRE(formatPropertyPercentage(0.5) == "50%");
    REQUIRE(formatPropertyPercentage(0.76562) == "77%");
    REQUIRE(formatPropertyFrequency(880.0) == "880 Hz");
    REQUIRE(formatPropertyFrequency(2756.25) == "2.8 kHz");
    REQUIRE(parsePropertyFrequency("880 Hz", 0.0, 22050.0).value()
            == Catch::Approx(880.0));
    REQUIRE(parsePropertyFrequency("2.8 kHz", 0.0, 22050.0).value()
            == Catch::Approx(2800.0));
    REQUIRE_FALSE(parsePropertyFrequency("23 kHz", 0.0, 22050.0).has_value());
}

TEST_CASE("Property readouts separate numeric text from stable units",
        "[cycle-v2][ui][property-controls][readout]") {
    REQUIRE(splitPropertyValueText("0.77")
            == PropertyValueText { "0.77", {} });
    REQUIRE(splitPropertyValueText("50%")
            == PropertyValueText { "50", "%" });
    REQUIRE(splitPropertyValueText("880 Hz")
            == PropertyValueText { "880", "Hz" });
    REQUIRE(splitPropertyValueText("2.8 kHz")
            == PropertyValueText { "2.8", "kHz" });
    REQUIRE(splitPropertyValueText("-6 dB")
            == PropertyValueText { "-6", "dB" });
    REQUIRE(splitPropertyValueText(String::fromUTF8("1\xc3\x97"))
            == PropertyValueText { "1", String::fromUTF8("\xc3\x97") });
}

TEST_CASE("Property value editing preserves geometry and keeps units external",
        "[cycle-v2][ui][property-controls][readout][focus]") {
    ScopedJuceInitialiser_GUI juce;
    Component owner;
    owner.setBounds(0, 0, 360, 60);
    owner.addToDesktop(ComponentPeer::windowIsTemporary);
    owner.setVisible(true);
    PropertySliderRow row(owner, "Frequency");
    row.slider.setRange(20.0, 20000.0, 0.01);
    row.configureValuePresentation(
            formatPropertyFrequency,
            [](const String& text) {
                return parsePropertyFrequency(text, 20.0, 20000.0);
            },
            1000.0,
            10.0,
            1.0,
            "Frequency help");
    row.setBounds({ 0, 0, 340, 30 }, 88, 8, 72);
    row.slider.setValue(2756.25, sendNotificationSync);

    REQUIRE(row.numericValueText() == "2.8");
    REQUIRE(row.unitText() == "kHz");
    REQUIRE(row.valueText() == "2.8 kHz");
    REQUIRE(row.value.findColour(Label::backgroundColourId).isTransparent());
    REQUIRE(row.value.findColour(Label::outlineColourId).isTransparent());
    REQUIRE_FALSE(row.value.getBounds().intersects(row.unit.getBounds()));

    row.value.showEditor();
    TextEditor* editor = row.value.getCurrentTextEditor();
    REQUIRE(editor != nullptr);
    REQUIRE(editor->getJustificationType() == Justification::centredRight);
    REQUIRE(editor->getText() == "2.8");
    REQUIRE(editor->getHighlightedRegion() == Range<int>(0, 3));
    REQUIRE(editor->getFont().getHeight()
            == Catch::Approx(row.value.getFont().getHeight()));
    REQUIRE(row.unit.isVisible());
    REQUIRE(row.unit.getText() == "kHz");

    editor->setText("3.1", true);
    row.value.hideEditor(false);
    REQUIRE(row.slider.getValue() == Catch::Approx(3100.0));
    REQUIRE(row.numericValueText() == "3.1");
    REQUIRE(row.unitText() == "kHz");
    REQUIRE(row.valueText() == "3.1 kHz");
}

TEST_CASE("Property slider indicator remains centred at fractional positions",
        "[cycle-v2][ui][property-controls][geometry]") {
    for (float centreX : { 40.f, 40.25f, 40.5f, 40.75f, 41.f }) {
        const Rectangle<float> thumb(
                centreX - PropertyControlMetrics::thumbWidth * 0.5f,
                8.f,
                PropertyControlMetrics::thumbWidth,
                PropertyControlMetrics::indicatorHeight);
        const Rectangle<float> indicator = propertySliderIndicatorBounds(thumb);

        REQUIRE(indicator.getCentreX() == Catch::Approx(thumb.getCentreX()));
        REQUIRE(indicator.getCentreY() == Catch::Approx(thumb.getCentreY()));
        REQUIRE(indicator.getWidth() <= 2.f);
        REQUIRE(indicator.getHeight() >= 14.f);
    }
}

TEST_CASE("Property slider landmarks share the interactive value track",
        "[cycle-v2][ui][property-controls][geometry][landmarks]") {
    ScopedJuceInitialiser_GUI juce;
    PrecisionSlider slider;
    slider.setBounds(0, 0, 920, 30);
    slider.setRange(0.0, 1.0, 0.00001);

    const Rectangle<float> visibleTrack = propertySliderTrackBounds(
            slider.getLocalBounds().toFloat());
    const Rectangle<float> interactiveTrack = slider.getLookAndFeel()
            .getSliderLayout(slider)
            .sliderBounds
            .toFloat();
    REQUIRE(interactiveTrack.getX() == Catch::Approx(visibleTrack.getX()));
    REQUIRE(interactiveTrack.getRight() == Catch::Approx(visibleTrack.getRight()));

    for (double value : { 0.0, 0.25, 0.5, 0.75, 1.0 }) {
        REQUIRE(propertySliderValuePosition(slider, value)
                == Catch::Approx(visibleTrack.getX()
                        + visibleTrack.getWidth() * (float) value));
    }

    slider.setSkewFactor(2.0);
    REQUIRE(propertySliderValuePosition(slider, 0.25)
            == Catch::Approx(visibleTrack.getX()
                    + visibleTrack.getWidth()
                            * (float) slider.valueToProportionOfLength(0.25)));
}

TEST_CASE("Morph slider presentation uses a precise line marker",
        "[cycle-v2][ui][property-controls][morph][geometry]") {
    const Rectangle<float> bounds { 10.f, 20.f, 180.f, 30.f };
    const Rectangle<float> marker = morphSliderIndicatorBounds(bounds, 0.25);

    REQUIRE(marker.getCentreX()
            == Catch::Approx(bounds.getX() + bounds.getWidth() * 0.25f));
    REQUIRE(marker.getCentreY() == Catch::Approx(bounds.getCentreY()));
    REQUIRE(marker.getWidth() <= 2.f);
    REQUIRE(marker.getHeight() >= 14.f);
}

TEST_CASE("Property slider supports semantic entry, invalid correction, and keyboard precision",
        "[cycle-v2][ui][property-controls][interaction]") {
    ScopedJuceInitialiser_GUI juce;
    Component owner;
    PropertySliderRow row(owner, "Amount");
    row.slider.setRange(0.0, 1.0, 0.00001);
    row.configureValuePresentation(
            formatPropertyPercentage,
            parsePropertyPercentage,
            0.0,
            0.01,
            0.001,
            "Amount help");
    row.setBounds({ 0, 0, 312, 30 });

    int dragStarts = 0;
    int dragEnds = 0;
    row.slider.onDragStart = [&dragStarts] { ++dragStarts; };
    row.slider.onDragEnd = [&dragEnds] { ++dragEnds; };

    row.slider.setValue(0.76562, sendNotificationSync);
    REQUIRE(row.valueText() == "77%");
    REQUIRE(row.valueTextIsValid());
    REQUIRE(row.slider.getDoubleClickReturnValue() == 0.0);

    row.value.setText("37.5%", sendNotificationSync);
    REQUIRE(row.slider.getValue() == Catch::Approx(0.375));
    REQUIRE(row.valueText() == "38%");
    REQUIRE(row.valueTextIsValid());
    REQUIRE(dragStarts == 1);
    REQUIRE(dragEnds == 1);

    row.value.setText("not a value", sendNotificationSync);
    REQUIRE(row.slider.getValue() == Catch::Approx(0.375));
    REQUIRE(row.valueText() == "not a value");
    REQUIRE(row.numericValueText() == "not a value");
    REQUIRE(row.unitText() == "%");
    REQUIRE_FALSE(row.valueTextIsValid());
    REQUIRE(dragStarts == 1);
    REQUIRE(dragEnds == 1);

    row.value.setText("50", sendNotificationSync);
    REQUIRE(row.slider.getValue() == Catch::Approx(0.5));
    REQUIRE(row.valueText() == "50%");
    REQUIRE(row.valueTextIsValid());
    REQUIRE(dragStarts == 2);
    REQUIRE(dragEnds == 2);

    REQUIRE(row.slider.keyPressed(KeyPress(KeyPress::rightKey)));
    REQUIRE(row.slider.getValue() == Catch::Approx(0.51));
    REQUIRE(row.slider.keyPressed(KeyPress(
            KeyPress::rightKey,
            ModifierKeys::shiftModifier,
            0)));
    REQUIRE(row.slider.getValue() == Catch::Approx(0.511));
    REQUIRE(dragStarts == 4);
    REQUIRE(dragEnds == 4);
}

TEST_CASE("Property slider supports semantic keyboard steps and wider values",
        "[cycle-v2][ui][property-controls][interaction]") {
    ScopedJuceInitialiser_GUI juce;
    Component owner;
    PropertySliderRow row(owner, "Amount");
    row.slider.setRange(0.0, 1.0, 0.00001);
    row.configureValuePresentation(
            formatPropertyPercentage,
            parsePropertyPercentage,
            0.0,
            0.01,
            0.001,
            "Amount help");
    row.slider.setKeyboardStepper([](double current, bool increase, bool fine) {
        const double amount = current * current * current;
        const double nextAmount = jlimit(
                0.0,
                1.0,
                amount + (increase ? 1.0 : -1.0) * (fine ? 0.001 : 0.01));
        return std::cbrt(nextAmount);
    });
    row.setBounds({ 0, 0, 324, 30 }, 88, 8, 72);

    REQUIRE_FALSE(row.currentLayout().compact);
    REQUIRE(row.currentLayout().value.getWidth() == 72);
    REQUIRE(row.currentLayout().usableTrackWidth()
            == PropertyControlMetrics::minimumUsableTrackWidth);

    row.slider.setValue(0.5, sendNotificationSync);
    REQUIRE(row.slider.keyPressed(KeyPress(KeyPress::rightKey)));
    REQUIRE(std::pow(row.slider.getValue(), 3.0) == Catch::Approx(0.135).margin(0.00001));
    REQUIRE(row.slider.keyPressed(KeyPress(
            KeyPress::leftKey,
            ModifierKeys::shiftModifier,
            0)));
    REQUIRE(std::pow(row.slider.getValue(), 3.0) == Catch::Approx(0.134).margin(0.00001));
}

TEST_CASE("Cube face drags preserve the third coordinate and reach both axis endpoints",
        "[cycle-v2][ui][property-controls][morph-face]") {
    for (const float size : { 170.f, 230.f }) {
        const MorphSpaceLayout space({ 20.f, 30.f, size, size }, MorphDimensions(3));
        REQUIRE(space.cubeFaceAt({ -100.f, -100.f }) == -1);
        for (int held = 0; held < 3; ++held) {
            const auto axes = MorphSpaceLayout::cubeFaceAxes(held);
            const auto source = space.cubeFacePoint(held, 0.5f, 0.5f);
            REQUIRE(space.cubeFaceAt(source) == held);
            const std::array<float, 3> before { 0.31f, 0.43f, 0.57f };
            REQUIRE(space.dragCubeFace(held, {}, before) == before);
            for (const float value : { 0.f, 0.25f, 0.75f, 1.f }) {
                auto expected = before;
                expected[(size_t) axes[0]] = value;
                expected[(size_t) axes[1]] = 1.f - value;
                const auto delta = space.project(expected[1], expected[2], expected[0])
                        - space.project(before[1], before[2], before[0]);
                const auto actual = space.dragCubeFace(held, delta, before);
                for (int axis = 0; axis < 3; ++axis) {
                    REQUIRE(actual[(size_t) axis] == Catch::Approx(expected[(size_t) axis]).margin(1.e-6f));
                }
                REQUIRE(actual[(size_t) held] == before[(size_t) held]);
            }
        }
    }
    const MorphSpaceLayout reduced({ 0.f, 0.f, 200.f, 200.f }, MorphDimensions(2));
    REQUIRE(reduced.cubeFaceAt({ 100.f, 100.f }) == -1);
}
