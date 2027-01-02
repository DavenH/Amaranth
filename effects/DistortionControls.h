#pragma once

#include <Binary/Images.h>
#include <Midi/CanvasChromePalette.h>
#include <UI/Properties/CanvasChromeMetrics.h>

#include "DistortionModel.h"

namespace Effects {

class DistortionControls final : public Component {
    class Power final : public Button {
    public:
        Power(String name, Colour ink) : Button(name), accent(ink) {
            setClickingTogglesState(true);
            setTitle(name);
            setTooltip("Enable or bypass " + name);
        }

        void paintButton(Graphics& g, bool over, bool down) override {
            static const auto bolt = PNGImageFormat::loadFrom(Images::icons_png, Images::icons_pngSize)
                    .getClippedImage({ 5 * 24, 5 * 24, 24, 24 });
            const auto tile = getLocalBounds().withWidth(26).withSizeKeepingCentre(26, 26);
            const bool on = getToggleState();
            const auto ink = on ? accent : Colour(0xff8090a1);
            g.setColour(Colour(0xff151b22).interpolatedWith(ink, over || down ? 0.24f : on ? 0.13f : 0.f));
            g.fillRoundedRectangle(tile.toFloat(), 5);
            g.setColour(hasKeyboardFocus(false) ? Colour(0xff83baff) : ink.withAlpha(0.55f));
            g.drawRoundedRectangle(tile.toFloat().reduced(0.5f), 5, 1);
            g.setColour(ink);
            g.drawImageAt(bolt, tile.getX() + 1, tile.getY() + 1, true);
            g.setFont(FontOptions(Amaranth::Properties::CanvasChromeMetrics::sectionTitleFontSize, Font::bold));
            g.setColour(on ? Amaranth::CanvasChromePalette::text : Colour(0xff9eabb9));
            g.drawText(getButtonText(), getLocalBounds().withTrimmedLeft(34), Justification::centredLeft);
        }

        const Colour accent;
    };

    class AutoGain final : public ToggleButton {
    public:
        AutoGain() : ToggleButton("Auto gain") {
            setTooltip("Trim the gain the waveshaper adds at -12 dBFS. This only reduces level and cannot guarantee equal loudness.");
        }

        void paintButton(Graphics& g, bool over, bool down) override {
            const auto box = getLocalBounds().withWidth(14).withSizeKeepingCentre(14, 14).toFloat();
            g.setColour(getToggleState() ? Colour(0xffffab74) : Colour(0xff36424f));
            g.fillRoundedRectangle(box, 2);
            if (getToggleState()) {
                g.setColour(Colour(0xff222934));
                const auto tick = getLookAndFeel().getTickShape(10.f);
                g.fillPath(tick, tick.getTransformToScaleToFit(box.reduced(1), true));
            }
            g.setColour(over || down || hasKeyboardFocus(false) ? Colours::white : Colour(0xffc2cbd5));
            g.setFont(FontOptions(13.f));
            g.drawText(getButtonText(), getLocalBounds().withTrimmedLeft(20), Justification::centredLeft);
        }
    };

    class Action final : public Button {
    public:
        explicit Action(String text, int inset = 0) : Button(text), indent(inset) { setTitle(text); }

        void paintButton(Graphics& g, bool over, bool down) override {
            const auto bounds = getLocalBounds();
            if (over || down || hasKeyboardFocus(false) || getToggleState()) {
                g.setColour(getToggleState() ? Colour(0xff31465d) : Colours::white.withAlpha(0.09f));
                g.fillRoundedRectangle(bounds.toFloat(), 4);
            }
            g.setColour(Amaranth::CanvasChromePalette::text);
            g.setFont(FontOptions(13.f));
            g.drawText(getButtonText(), bounds.withTrimmedLeft(indent), Justification::centred);
        }

    private:
        const int indent;
    };

public:
    explicit DistortionControls(Processor& effect) {
        const auto add = [this](Button& control, String id) {
            addAndMakeVisible(control);
            control.setComponentID(id);
            control.setMouseCursor(MouseCursor::PointingHandCursor);
        };
        add(shape, "shape");
        add(body, "ir");
        add(level, "auto");
        add(envelope, "editGain");
        add(open, "loadIR");
        add(more, "irMenu");
        envelope.setClickingTogglesState(true);
        more.setTitle("Impulse actions");
        more.setTooltip("Impulse actions");
        for (Button* button : std::array<Button*, 3> { &shape, &body, &level }) {
            attachments.add(new ButtonParameterAttachment(*effect.state.getParameter(button->getComponentID()), *button));
        }
        more.onClick = [this] { showMenu(); };
    }

    void resized() override {
        const int right = getWidth() - 10;
        shape.setBounds(8, 6, 125, 30);
        level.setBounds(145, 6, 86, 30);
        body.setBounds((getWidth() + stageGap) / 2 + 8, 6, 125, 30);
        envelope.setBounds(right - 257, 7, 123, 28);
        open.setBounds(right - 124, 7, 99, 28);
        more.setBounds(right - 25, 7, 25, 28);
    }

    void paint(Graphics& g) override {
        const int width = (getWidth() - stageGap) / 2;
        paintStage(g, shape, getLocalBounds().removeFromLeft(width));
        paintStage(g, body, getLocalBounds().removeFromRight(width));
        auto box = open.getBounds().getUnion(more.getBounds()).toFloat();
        g.setColour(Colour(0xff242e38));
        g.fillRoundedRectangle(box, 5);
        g.setColour(Colour(0xff465464));
        g.drawRoundedRectangle(box.reduced(0.5f), 5, 1);
        g.drawVerticalLine(more.getX(), box.getY(), box.getBottom());
        g.setColour(Colour(0xffacb8c6));
        Path arrow;
        const float x = (float) more.getBounds().getCentreX();
        arrow.addTriangle(x - 4, 19, x + 4, 19, x, 24);
        g.fillPath(arrow);
        static const auto folder = PNGImageFormat::loadFrom(Images::icons_png, Images::icons_pngSize)
                .getClippedImage({ 5 * 24, 0, 24, 24 });
        g.setColour(Colour(0xffd2d9e2));
        g.drawImageWithin(folder, open.getX() + 7, 10, 22, 22, RectanglePlacement::centred, true);
    }

    void setEditing(bool editing) {
        envelope.setToggleState(editing, dontSendNotification);
        envelope.setButtonText(editing ? "Done" : "Edit gain envelope");
        envelope.setTitle(envelope.getButtonText());
    }

    Power shape { "Waveshaper", Colour(0xffffab74) };
    Power body { "IR modeller", Colour(0xff8ecac2) };
    AutoGain level;
    Action envelope { "Edit gain envelope" };
    Action open { "Load IR...", 20 };
    Action more { "" };
    std::function<void()> reset;

private:
    static void paintStage(Graphics& g, const Power& button, Rectangle<int> bounds) {
        const auto base = Colour(0xff1a212a);
        const auto tint = button.getToggleState() ? base.interpolatedWith(button.accent, 0.07f) : base;
        g.setGradientFill(ColourGradient(tint, (float) bounds.getX(), 0, base, bounds.getX() + bounds.getWidth() * 0.74f, 0, false));
        g.fillRoundedRectangle(bounds.withHeight(bounds.getHeight() + 6).toFloat(), 6);
        g.setColour(Colour(0xff363e48));
        g.fillRect(bounds.removeFromBottom(1));
    }

    void showMenu() {
        PopupMenu menu;
        menu.addItem(1, "Reset impulse");
        const auto options = PopupMenu::Options().withTargetComponent(&more).withTargetScreenArea(more.getScreenBounds());
        menu.showMenuAsync(options, [safe = SafePointer<DistortionControls>(this)](int choice) {
            if (safe) {
                safe->more.grabKeyboardFocus();
                if (choice == 1) {
                    safe->reset();
                }
            }
        });
    }

    OwnedArray<ButtonParameterAttachment> attachments;
};

}
