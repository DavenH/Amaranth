#include <Binary/Gradients.h>
#include <UI/GrainWash.h>
#include <Midi/CanvasChromePalette.h>
#include <UI/Properties/PropertyControls.h>
#include <UI/Properties/PropertySegmentedSelector.h>
#include <UI/Properties/CanvasChromeMetrics.h>

#include "Processor.h"

namespace Effects {

using namespace Amaranth::Properties;
namespace Chrome = Amaranth::CanvasChromePalette;

static const Colour copper(0xffff945e);

static constexpr int rowStride = 46;

Rectangle<float> Plot::axes(Rectangle<float> bounds, float sideInset) {
    return bounds.reduced(sideInset, 0).withTrimmedTop(8).withTrimmedBottom(16);
}

void Plot::intercept(Graphics& g, Point<float> centre, Colour colour, float diameter) {
    const auto core = Rectangle<float>(diameter, diameter).withCentre(centre);
    g.setColour(Chrome::canvasBackground);
    g.fillEllipse(core.expanded(1.5f));
    g.setColour(colour);
    g.fillEllipse(core);
}

Colour Plot::gridColour(bool major) {
    return Chrome::mutedText.withAlpha(major ? 0.17f : 0.06f);
}

void Plot::grid(int columns, int rows, int majorX, int majorY) const {
    for (int i = 0; i <= columns; ++i) {
        g.setColour(gridColour(i % majorX == 0));
        g.drawVerticalLine(roundToInt(area.getX() + area.getWidth() * i / columns), area.getY(), area.getBottom());
    }
    for (int i = 0; i <= rows; ++i) {
        g.setColour(gridColour(i % majorY == 0));
        g.drawHorizontalLine(roundToInt(area.getY() + area.getHeight() * i / rows), area.getX(), area.getRight());
    }
}

Colour Plot::accent(float level) const {
    static const Image ramp = PNGImageFormat::loadFrom(Gradients::burntalum_png, Gradients::burntalum_pngSize);
    return ramp.getPixelAt(roundToInt((ramp.getWidth() - 1) * jmap(jlimit(0.f, 1.f, level), 0.65f, 0.95f)), 0);
}

// Layer broad, uneven pools and smaller blooms once. Keep the pigment
// fixed in editor coordinates as the response moves over it.
static Image pigmentWash() {
    Image wash(Image::ARGB, 680, 240, true, SoftwareImageType());
    Graphics brush(wash);
    Random random(0x45ac12);
    for (int radius : { 74, 32, 14, 7 }) {
        const int count = wash.getWidth() * wash.getHeight() / (radius * radius);
        for (int i = 0; i < count; ++i) {
            const float x = random.nextFloat() * wash.getWidth();
            const float y = random.nextFloat() * wash.getHeight();
            const float r = radius * (0.6f + random.nextFloat());
            const auto pigment = random.nextBool() ? Colour(0xffffbd71) : Colour(0xff371613);
            const float strength = radius > 20 ? 0.085f : 0.045f;
            ColourGradient bloom(pigment.withAlpha(strength), x, y,
                    pigment.withAlpha(0.f), x + r, y, true);
            bloom.addColour(0.78, pigment.withAlpha(strength * 0.48f));
            brush.setGradientFill(bloom);
            brush.fillEllipse(x - r, y - r, r * 2, r * 2);
        }
    }
    return wash;
}

void Plot::trace(Path line, float baseline, int textureOffset) const {
    Path fill = line;
    const auto extent = line.getBounds();
    fill.lineTo(extent.getRight(), baseline);
    fill.lineTo(extent.getX(), baseline);
    fill.closeSubPath();
    {
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(fill);
        g.setGradientFill(ColourGradient(accent(0.72f).withAlpha(0.5f), 0, area.getY(),
                accent(0.25f).withAlpha(0.1f), 0, area.getBottom(), false));
        g.fillRect(area);
        static const Image wash = pigmentWash();
        g.setOpacity(0.31f);
        const float width = jmax(bounds.getWidth(), (float) wash.getWidth());
        const float height = jmax(bounds.getHeight(), (float) wash.getHeight());
        g.drawImage(wash, { (float) -textureOffset, bounds.getY(), width, height }, RectanglePlacement::stretchToFit);
    }
    g.setColour(accent(0.84f));
    g.strokePath(line, PathStrokeType(1.7f));
}

void Plot::label(String text, float x, float y) const {
    g.setColour(Chrome::mutedText);
    g.setFont(FontOptions(CanvasChromeMetrics::legendFontSize));
    g.drawText(text, roundToInt(x) - 48, roundToInt(y) - 7, 96, 14, Justification::centred);
}

void Plot::tick(String text, float x) const {
    label(text, x, area.getBottom() + 9);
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
        setCompactLayout(true, 10);
        slider.setIndicatorHeight(12.f);
        configureValuePresentation([unit = c.unit, step = c.step](double v) {
            return String(v, step >= 1 ? 0 : step >= 0.1f ? 1 : 2) + unit;
        }, [unit = c.unit](const String& text) {
            return parsePropertyNumber(text, unit);
        }, c.initial, c.step, c.step, {});
    }

private:
    AudioProcessorValueTreeState::SliderAttachment attachment;
};

class PresetBar final : public Component {
public:
    explicit PresetBar(Processor& processor) : effect(processor) {
        setup(previous, String::charToString(0x2039), "Previous preset", 0, 24);
        setup(name, effect.presetTitle(), "Preset menu", 26, 142);
        setup(next, String::charToString(0x203a), "Next preset", 170, 24);
        addAndMakeVisible(side);
        side.setBounds(201, 0, 46, 24);
        refresh();
        previous.onClick = [this] { step(-1); };
        next.onClick = [this] { step(1); };
        name.onClick = [this] { menu(); };
        side.onChange = [this](const String& value) {
            if ((value == "B") != effect.comparing()) {
                effect.compare();
                refresh();
            }
        };
    }

    void refresh() {
        name.setButtonText(effect.presetTitle());
        const String target = effect.comparing() ? "B" : "A";
        if (target != side.selectedValue()) {
            side.setSelectedValue(target);
        }
    }

private:
    void setup(TextButton& button, String text, String title, int x, int width) {
        addAndMakeVisible(button);
        stylePropertyButton(button, text);
        button.setTitle(title);
        button.setComponentID(title);
        button.setBounds(x, 0, width, 24);
    }

    void step(int delta) {
        const int count = effect.getNumPrograms();
        effect.setCurrentProgram((effect.getCurrentProgram() + count + delta) % count);
    }

    void menu() {
        PopupMenu menu;
        for (int i = 0; i < effect.getNumPrograms(); ++i) {
            menu.addItem(i + 1, effect.getProgramName(i), true, effect.presetTitle() == effect.getProgramName(i));
        }
        menu.addSeparator();
        menu.addItem(101, "Open preset...");
        menu.addItem(102, "Save preset as...");
        const auto anchor = name.getScreenBounds();
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&name).withTargetScreenArea(anchor),
                [safe = SafePointer<PresetBar>(this)](int id) {
                    if (!safe || !id) {
                        return;
                    }
                    if (id >= 101) {
                        safe->choose(id == 102);
                    } else {
                        safe->effect.setCurrentProgram(id - 1);
                    }
                });
    }

    void choose(bool save) {
        chooser = std::make_unique<FileChooser>(save ? "Save preset" : "Open preset",
                File::getSpecialLocation(File::userDocumentsDirectory), "*.amfx");
        const int mode = save ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
                : FileBrowserComponent::openMode;
        chooser->launchAsync(mode | FileBrowserComponent::canSelectFiles,
                [safe = SafePointer<PresetBar>(this), save](const FileChooser& browser) {
                    const auto file = browser.getResult();
                    if (!safe || file == File()) {
                        return;
                    }
                    const bool ok = save ? safe->effect.savePreset(file.withFileExtension(".amfx"))
                            : safe->effect.loadPreset(file);
                    if (!ok) {
                        AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, "Preset",
                                save ? "Could not write the preset." : "Choose a preset for " + safe->effect.getName());
                    }
                });
    }

    Processor& effect;
    TextButton previous;
    TextButton name;
    TextButton next;
    PropertySegmentedSelector side {{
        { "A", "A", "compareA", "Compare A" },
        { "B", "B", "compareB", "Compare B" }
    }};
    std::unique_ptr<FileChooser> chooser;
};

class Editor final : public AudioProcessorEditor, private Timer {
public:
    explicit Editor(Processor& owner) :
            AudioProcessorEditor(owner)
        ,   effect(owner)
        ,   overlay(effect.createOverlay(*this))
        ,   presets(owner) {
        addAndMakeVisible(presets);
        if (overlay) {
            addAndMakeVisible(*overlay);
        }
        for (auto& c : effect.controls) {
            if (c.plotOnly) {
                continue;
            }
            auto* fader = faders.add(new Fader(*this, c, effect.state));
            fader->slider.onValueChange = [this] { repaint(); };
        }
        const int rows = (faders.size() + effect.columns - 1) / effect.columns;
        setSize(effect.editorWidth(), controlsTop() + rows * rowStride + 4);
        startTimerHz(24);
    }

    void resized() override {
        presets.setBounds(getWidth() - 411, 10, 247, 24);
        if (overlay) {
            overlay->setBounds(graph());
        }
        const int stride = (graph().getWidth() + 16) / effect.columns;
        for (int i = 0; i < faders.size(); ++i) {
            faders[i]->setBounds({ graph().getX() + stride * (i % effect.columns),
                    controlsTop() + rowStride * (i / effect.columns), stride - 16, rowStride });
        }
    }

    void paint(Graphics& g) override {
        g.fillAll(Chrome::surface);
        g.setColour(Chrome::text);
        g.setFont(FontOptions(CanvasChromeMetrics::editorTitleFontSize, Font::bold));
        g.drawText(effect.getName().fromFirstOccurrenceOf(" ", false, false), 18, 0, 136, 44,
                Justification::centredLeft);
        g.setFont(FontOptions(CanvasChromeMetrics::labelFontSize));
        drawOutput(g);
        const auto bounds = graph().toFloat();
        g.setColour(Chrome::canvasBackground);
        g.fillRoundedRectangle(bounds, CanvasChromeMetrics::controlCornerRadius);
        static const Image paper = Amaranth::makeGrainWash();
        g.setTiledImageFill(paper, 0, 0, 0.22f);
        g.fillRoundedRectangle(bounds, CanvasChromeMetrics::controlCornerRadius);
        {
            Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(graph());
            effect.draw({ g, Plot::axes(bounds, 38), bounds });
        }
    }

private:
    Rectangle<int> graph() const {
        constexpr int inset = CanvasChromeMetrics::fullEditorHorizontalInset;
        return { inset, CanvasChromeMetrics::fullEditorHeaderHeight, getWidth() - 2 * inset, effect.plotHeight() };
    }

    int controlsTop() const { return graph().getBottom() + 14; }

    void timerCallback() override {
        presets.refresh();
        if (revision != effect.revision()) {
            revision = effect.revision();
            repaint();
        }
        const float next = jmax(-60.f, level - 1.5f, Decibels::gainToDecibels(effect.peak.exchange(0)));
        if (next != level) {
            level = next;
            repaint(getWidth() - 162, 0, 150, 44);
        }
    }

    void drawOutput(Graphics& g) const {
        Graphics::ScopedSaveState save(g);
        g.setOrigin(getWidth() - 155, 0);
        for (int i = 0; i < 18; ++i) {
            g.setColour(i < (level + 60.f) * 0.3f ? copper : Colour(0xff415261));
            g.fillRect(i * 4, 18, 3, 8);
        }
        g.setColour(level > 0 ? copper : Chrome::text);
        g.drawText(level <= -60 ? "-inf dB" : String(level, 1) + " dB", 73, 0, 64, 44,
                Justification::centredRight);
    }

    Processor& effect;
    std::unique_ptr<Component> overlay;
    PresetBar presets;
    OwnedArray<Fader> faders;
    int revision {};
    float level = -60;
};

AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }

}
