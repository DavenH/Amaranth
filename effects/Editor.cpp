#include <Binary/Gradients.h>

#include <Midi/CanvasChromePalette.h>
#include <UI/Properties/PropertyControls.h>
#include <UI/Properties/CanvasChromeMetrics.h>

#include "Processor.h"

namespace Effects {

using namespace Amaranth::Properties;
namespace Chrome = Amaranth::CanvasChromePalette;

static const Colour copper(0xffff945e);

void Plot::grid(int columns, int rows, int majorX, int majorY) const {
    for (int i = 0; i <= columns; ++i) {
        g.setColour(Colour(i % majorX == 0 ? 0xff2d3641 : 0xff1e252e));
        g.drawVerticalLine(roundToInt(area.getX() + area.getWidth() * i / columns), area.getY(), area.getBottom());
    }
    for (int i = 0; i <= rows; ++i) {
        g.setColour(Colour(i % majorY == 0 ? 0xff2d3641 : 0xff1e252e));
        g.drawHorizontalLine(roundToInt(area.getY() + area.getHeight() * i / rows), area.getX(), area.getRight());
    }
}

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
    g.setColour(Chrome::mutedText);
    g.setFont(FontOptions(12.f));
    g.drawText(text, roundToInt(x) - 48, roundToInt(y) - 9, 96, 18, Justification::centred);
}

class Fader final : public PropertySliderRow {
public:
    Fader(Component& owner, const Control& c, AudioProcessorValueTreeState& state) :
            PropertySliderRow(owner, c.name)
        ,   attachment(state, c.id, slider) {
        slider.setName(c.name);
        slider.setRelativeDragDistance(300);
        slider.setKeyboardShortcutHandler([this](const KeyPress& key) {
            if (key != KeyPress::returnKey) {
                return false;
            }
            value.showEditor();
            return true;
        });
        setCompactLayout(true);
        configureValuePresentation([unit = c.unit, step = c.step](double v) {
            return String(v, step >= 1 ? 0 : step >= 0.1f ? 1 : 2) + unit;
        }, [unit = c.unit](const String& text) {
            return parsePropertyNumber(text, unit);
        }, c.initial, c.step, c.step, "Shift-drag for fine control. Double-click resets. Return edits the value.");
    }

private:
    AudioProcessorValueTreeState::SliderAttachment attachment;
};

class Editor final : public AudioProcessorEditor, private Timer {
public:
    explicit Editor(Processor& owner) :
            AudioProcessorEditor(owner)
        ,   effect(owner)
        ,   overlay(effect.createOverlay()) {
        if (overlay) {
            addAndMakeVisible(*overlay);
        }
        for (auto& c : effect.controls) {
            auto* fader = faders.add(new Fader(*this, c, effect.state));
            fader->slider.onValueChange = [this] { repaint(); };
        }
        const int rows = (faders.size() + effect.columns - 1) / effect.columns;
        setSize(680, controlsTop() + rows * PropertyControlMetrics::compactRowHeight + 4);
        startTimerHz(24);
    }

    void resized() override {
        if (overlay) {
            overlay->setBounds(graph());
        }
        const int stride = (graph().getWidth() + 16) / effect.columns;
        constexpr int height = PropertyControlMetrics::compactRowHeight;
        for (int i = 0; i < faders.size(); ++i) {
            faders[i]->setBounds({ graph().getX() + stride * (i % effect.columns),
                    controlsTop() + height * (i / effect.columns), stride - 16, height });
        }
    }

    void paint(Graphics& g) override {
        g.fillAll(Chrome::surface);
        g.setColour(Chrome::text);
        g.setFont(FontOptions(CanvasChromeMetrics::editorTitleFontSize, Font::bold));
        g.drawText(effect.getName().fromFirstOccurrenceOf(" ", false, false), 18, 0, 136, 44,
                Justification::centredLeft);
        g.setColour(Chrome::mutedText);
        g.setFont(FontOptions(CanvasChromeMetrics::labelFontSize));
        g.drawText(effect.description, 145, 0, 250, 44, Justification::centredLeft);
        drawOutput(g);
        const auto bounds = graph().toFloat();
        g.setColour(Chrome::canvasBackground);
        g.fillRoundedRectangle(bounds, CanvasChromeMetrics::controlCornerRadius);
        if (!overlay) {
            Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(graph());
            effect.draw({ g, bounds.reduced(38, 0).withTrimmedTop(16).withTrimmedBottom(28), bounds });
        }
    }

private:
    Rectangle<int> graph() const {
        constexpr int inset = CanvasChromeMetrics::fullEditorHorizontalInset;
        return { inset, CanvasChromeMetrics::fullEditorHeaderHeight, getWidth() - 2 * inset, effect.plotHeight() };
    }

    int controlsTop() const { return graph().getBottom() + 14; }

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
        g.setColour(Chrome::mutedText);
        g.drawText("OUT", 400, 0, 36, 44, Justification::centred);
        for (int i = 0; i < 36; ++i) {
            g.setColour(i < (level + 60.f) * 0.6f ? copper : Colour(0xff415261));
            g.fillRect(445 + i * 4, 18, 3, 8);
        }
        g.setColour(level > 0 ? copper : Chrome::text);
        g.drawText(level <= -60 ? "-inf dB" : String(level, 1) + " dB", 590, 0, 72, 44,
                Justification::centredRight);
    }

    Processor& effect;
    std::unique_ptr<Component> overlay;
    TooltipWindow tooltips { this, 800 };
    OwnedArray<Fader> faders;
    int revision {};
    float level = -60;
};

AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }

}
