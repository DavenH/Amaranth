#include <Binary/Gradients.h>

#include "Processor.h"

namespace Effects {

static const Colour ink(0xfff6ead9);
static const Colour muted(0xffb0b6bb);
static const Colour panel(0xff202d39);
static const Colour well(0xff111b25);
static const Colour copper(0xffff945e);

Colour Plot::accent(float level) const {
    static const Image ramp = PNGImageFormat::loadFrom(Gradients::burntalum_png, Gradients::burntalum_pngSize);
    return ramp.getPixelAt(roundToInt((ramp.getWidth() - 1) * jmap(jlimit(0.f, 1.f, level), 0.65f, 0.95f)), 0);
}

void Plot::trace(Path line, float baseline) const {
    g.setColour(accent(0.84f));
    g.strokePath(line, PathStrokeType(1.7f));
    auto bounds = line.getBounds();
    line.lineTo(bounds.getRight(), baseline);
    line.lineTo(bounds.getX(), baseline);
    line.closeSubPath();
    g.setGradientFill(ColourGradient(accent(0.72f).withAlpha(0.55f), 0, area.getY(),
            accent(0.25f).withAlpha(0.12f), 0, area.getBottom(), false));
    g.fillPath(line);
}

void Plot::label(String text, float x, float y) const {
    g.setColour(muted);
    g.setFont(13.f);
    g.drawText(text, roundToInt(x) - 48, roundToInt(y) - 9, 96, 18, Justification::centred);
}

class Tracks final : public LookAndFeel_V4 {
public:
    Slider::SliderLayout getSliderLayout(Slider& slider) override {
        auto bounds = slider.getLocalBounds();
        auto value = bounds.removeFromTop(23).removeFromRight(72);
        if (slider.getProperties().contains("unit")) {
            value.removeFromRight(24);
        }
        return { bounds, value };
    }

    void drawRotarySlider(Graphics& g, int x, int y, int w, int h, float position,
            float, float, Slider& slider) override {
        const auto track = Rectangle<float>(x + 5, y + h / 2 - 2, w - 10, 4);
        const float centre = track.getX() + track.getWidth() * position;
        g.setColour(Colour(0xff465464));
        g.fillRect(track);
        g.setColour(copper);
        const float anchor = slider.getMinimum() < 0 && slider.getMaximum() > 0
                ? track.getX() + track.getWidth() * slider.valueToProportionOfLength(0) : track.getX();
        g.fillRect(jmin(anchor, centre), track.getY(), std::abs(anchor - centre), 4.f);
        g.setColour(slider.isMouseOverOrDragging() || slider.hasKeyboardFocus(true) ? copper : ink);
        g.fillRoundedRectangle(centre - 5, track.getCentreY() - 7, 10, 14, 2);
        g.setColour(well);
        g.fillRect(centre - 0.5f, track.getCentreY() - 4, 1.f, 8.f);
    }
};

class Fader final : public Slider {
public:
    Fader(const Control& c, AudioProcessorValueTreeState& state) {
        setName(c.name);
        if (c.unit.isNotEmpty()) {
            getProperties().set("unit", c.unit);
        }
        setSliderStyle(RotaryHorizontalDrag);
        setTextBoxStyle(TextBoxRight, false, 72, 23);
        setWantsKeyboardFocus(true);
        setTooltip("Shift-drag for fine control. Double-click resets. Return edits the value.");
        setColour(textBoxTextColourId, ink);
        setColour(textBoxOutlineColourId, Colours::transparentBlack);
        setColour(textBoxHighlightColourId, copper.withAlpha(0.45f));
        attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(state, c.id, *this);

    }

    void mouseDown(const MouseEvent& event) override {
        setMouseDragSensitivity(event.mods.isShiftDown() ? 3000 : 300);
        Slider::mouseDown(event);
    }

    bool keyPressed(const KeyPress& key) override {
        if (key == KeyPress::returnKey) {
            showTextBox();
            return true;
        }
        return Slider::keyPressed(key);
    }

    void paint(Graphics& g) override {
        Slider::paint(g);
        g.setFont(14.f);
        g.setColour(hasKeyboardFocus(true) ? copper : muted);
        g.drawText(getName(), 4, 0, getWidth() - 76, 23, Justification::centredLeft);
        g.drawText(getProperties()["unit"].toString(), getWidth() - 24, 0, 23, 23, Justification::centredLeft);
    }

private:
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class Editor final : public AudioProcessorEditor, private Timer {
public:
    explicit Editor(Processor& owner) :
            AudioProcessorEditor(owner)
        ,   effect(owner) {
        setLookAndFeel(&tracks);
        for (auto& c : effect.controls) {
            auto* fader = faders.add(new Fader(c, effect.state));
            addAndMakeVisible(fader);
            fader->onValueChange = [this] { repaint(); };
        }
        const int rows = (faders.size() + effect.columns - 1) / effect.columns;
        setSize(680, 260 + rows * 52);
        startTimerHz(24);
    }

    ~Editor() override { setLookAndFeel(nullptr); }

    void resized() override {
        const int stride = 660 / effect.columns;
        for (int i = 0; i < faders.size(); ++i) {
            faders[i]->setBounds(16 + stride * (i % effect.columns), 251 + 52 * (i / effect.columns),
                    stride - 12, 46);
        }
    }

    void paint(Graphics& g) override {
        g.fillAll(panel);
        g.setColour(ink);
        g.setFont(Font(21.f, Font::bold));
        g.drawText(effect.getName().fromFirstOccurrenceOf(" ", false, false), 20, 1, 162, 52,
                Justification::centredLeft);
        g.setColour(muted);
        g.setFont(14.f);
        g.drawText(effect.description, 155, 1, 250, 52, Justification::centredLeft);
        g.setColour(well);
        g.fillRoundedRectangle(20, 54, 640, 180, 5);
        drawOutput(g);
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(20, 54, 640, 180);
        effect.draw({ g, { 60, 70, 560, 130 } });
    }

private:
    void timerCallback() override {
        if (revision != effect.revision()) {
            revision = effect.revision();
            repaint();
        }
        const float next = jmax(-60.f, level - 1.5f, Decibels::gainToDecibels(effect.peak.exchange(0)));
        if (next != level) {
            level = next;
            repaint(396, 0, 270, 50);
        }
    }

    void drawOutput(Graphics& g) const {
        g.setColour(muted);
        g.drawText("OUT", 400, 1, 36, 52, Justification::centred);
        for (int i = 0; i < 36; ++i) {
            g.setColour(i < (level + 60.f) * 0.6f ? copper : Colour(0xff415261));
            g.fillRect(445 + i * 4, 23, 3, 8);
        }
        g.setColour(level > 0 ? copper : ink);
        g.drawText(level <= -60 ? "-inf dB" : String(level, 1) + " dB", 590, 1, 70, 52,
                Justification::centredRight);
    }

    Processor& effect;
    Tracks tracks;
    TooltipWindow tooltips { this, 800 };
    OwnedArray<Fader> faders;
    int revision {};
    float level = -60;
};

AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }

}
