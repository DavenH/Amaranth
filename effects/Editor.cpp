#include <UI/GrainWash.h>
#include <Midi/CanvasChromePalette.h>
#include <UI/Properties/PropertyControls.h>
#include <UI/Properties/PropertySegmentedSelector.h>
#include <UI/Properties/CanvasChromeMetrics.h>

#include "EditorFonts.h"
#include "Processor.h"

namespace Effects {

using namespace Amaranth::Properties;
namespace Chrome = Amaranth::CanvasChromePalette;

static const Colour copper(0xffff945e);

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

void Plot::frequencyGrid(float upperHz) const {
    const float scale = area.getWidth() / std::log(upperHz / 20.f);
    for (int base : { 10, 100, 1000, 10000 }) {
        for (int multiple = 1; multiple < 10; ++multiple) {
            const int hz = base * multiple;
            if (hz < 20 || hz > upperHz) {
                continue;
            }
            const bool major = multiple == 1 || multiple == 2 || multiple == 5;
            const int x = roundToInt(area.getX() + std::log(hz / 20.f) * scale);
            g.setColour(gridColour(major));
            g.drawVerticalLine(x, area.getY(), area.getBottom());
            if (major) {
                tick(hz < 1000 ? String(hz) : String(hz / 1000) + "k", x);
            }
        }
    }
}

Colour Plot::accent(float level) const {
    return Amaranth::effectPlotAccent(level);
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
        g.setGradientFill(Amaranth::effectPlotFill(area));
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
    g.setFont(Fonts::legend());
    g.drawText(text, roundToInt(x) - 48, roundToInt(y) - 7, 96, 14, Justification::centred);
}

void Plot::tick(String text, float x) const {
    label(text, x, area.getBottom() + 9);
}

class Dial final : public PropertySliderRow, private MouseListener {
public:
    Dial(Component& owner, const Control& c, Processor& effect) :
            PropertySliderRow(owner, c.name)
        ,   control(c) {
        bind(effect);
        slider.setName(c.name);
        slider.setSliderStyle(Slider::RotaryVerticalDrag);
        slider.setMouseCursor(MouseCursor::UpDownResizeCursor);
        slider.setRelativeDragDistance(dialDragPixels);
        label.setFont(Fonts::caption());
        label.setColour(Label::textColourId, Chrome::text);
        label.setBorderSize({});
        label.setMouseCursor(MouseCursor::IBeamCursor);
        label.setTooltip(c.help);
        label.addMouseListener(this, false);
        value.setFont(Fonts::value());
        value.setMinimumHorizontalScale(0.55f);
        unit.setFont(Fonts::unit());
        unit.setColour(Label::textColourId, Chrome::navigationAccent);
        if (c.caption.isNotEmpty()) {
            label.setText(c.caption, dontSendNotification);
        }
        slider.setKeyboardShortcutHandler([this](const KeyPress& key) {
            if (key != KeyPress::returnKey) {
                return false;
            }
            value.showEditor();
            return true;
        });
        if (!c.choices.isEmpty()) {
            configureValuePresentation([choices = c.choices](double v) {
                return choices[roundToInt(v)];
            }, [choices = c.choices, unit = c.unit](const String& text) -> std::optional<double> {
                const auto number = parsePropertyNumber(text, unit);
                for (int index = 0; index < choices.size(); ++index) {
                    if (number && *number == choices[index].getDoubleValue()) {
                        return index;
                    }
                }
                return {};
            }, c.initial, 1, 1, c.help);
            return;
        }
        configureValuePresentation([unit = c.unit, step = c.step](double v) {
            if (step >= 1) {
                return String(roundToInt(v)) + unit;
            }
            const auto number = String(v, step >= 0.1f ? 1 : 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".");
            return (number == "-0" ? String("0") : number) + unit;
        }, [unit = c.unit](const String& text) {
            return parsePropertyNumber(text, unit);
        }, c.initial, c.step, c.step, c.help);
    }

    void bind(Processor& effect) {
        const auto next = effect.dialParameter(control);
        if (id != next) {
            id = next;
            attachment.reset();
            attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(effect.state, id, slider);
        }
    }

    void setAlpha(float alpha) {
        label.setAlpha(alpha);
        slider.setAlpha(alpha);
        value.setAlpha(alpha);
        unit.setAlpha(alpha);
    }

private:
    void mouseUp(const MouseEvent& event) override {
        if (event.mouseWasClicked() && event.mods.isLeftButtonDown()) {
            value.showEditor();
        }
    }

    const Control& control;
    String id;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class DialHeadings final : public DialOverlay {
public:
    explicit DialHeadings(const std::vector<DialGroup>& groups) {
        setInterceptsMouseClicks(false, false);
        const Colour colours[] { Colour(0xffffab74), Colour(0xff8ecac2), Chrome::focus };
        for (size_t i = 0; i < groups.size(); ++i) {
            const auto accent = i + 1 == groups.size() ? Chrome::navigationAccent : colours[i % std::size(colours)];
            sections.push_back({ groups[i], accent, {} });
            columns += groups[i].span;
        }
    }

    int dialHeaderHeight() const override { return 20; }

    void attachStages(Processor& effect, const OwnedArray<Dial>& dials) {
        int first = 0;
        for (auto& section : sections) {
            const int end = first + section.group.count;
            if (section.group.enabledBy.isNotEmpty()) {
                auto* parameter = effect.state.getParameter(section.group.enabledBy);
                auto* listener = stages.add(new ParameterAttachment(*parameter,
                        [this, &effect, &dials, &section, first, end](float on) {
                            section.alpha = on > 0 ? 1.f : 0.4f;
                            for (int i = 0; i < dials.size(); ++i) {
                                const int slot = effect.dialPosition(i);
                                if (slot >= first && slot < end) {
                                    dials[i]->setAlpha(section.alpha);
                                }
                            }
                            repaint();
                        }));
                listener->sendInitialUpdate();
            }
            first = end;
        }
    }

    bool hasStages() const { return !stages.isEmpty(); }

    void resized() override {
        // Leave roughly a third of a knob cell between neighbouring sections.
        const int gaps = (int) sections.size() - 1;
        const int width = getWidth() * 3 / (columns * 3 + gaps);
        const int space = getWidth() - columns * width;
        int column = 0;
        for (int i = 0; i < (int) sections.size(); ++i) {
            auto& section = sections[i];
            const int left = column * width + i * space / jmax(1, gaps);
            section.bounds = { left, 0, section.group.span * width, getHeight() };
            column += section.group.span;
        }
    }

    Placement placeDial(int slot, Rectangle<int> row) const override {
        for (const auto& section : sections) {
            const int count = section.group.count;
            if (slot < count) {
                const int width = section.bounds.getWidth();
                const int left = section.bounds.getX() + width * slot / count;
                const int right = section.bounds.getX() + width * (slot + 1) / count;
                return { row.withX(left).withWidth(right - left), section.accent };
            }
            slot -= count;
        }
        jassertfalse;
        return {};
    }

    void paint(Graphics& g) override {
        const auto font = Fonts::section();
        g.setFont(font);
        for (const auto& section : sections) {
            const auto& name = section.group.name;
            const auto heading = propertyGroupLabelLayout(section.bounds.toFloat(), font.getStringWidthFloat(name) + 10);
            g.setColour(section.accent.withAlpha(0.32f * section.alpha));
            g.fillRect(heading.leftRule);
            g.fillRect(heading.rightRule);
            g.setColour(section.accent.withAlpha(section.alpha));
            g.drawText(name, heading.text, Justification::centred);
        }
    }

private:
    struct Section {
        const DialGroup& group;
        Colour accent;
        Rectangle<int> bounds;
        float alpha = 1.f;
    };

    std::vector<Section> sections;
    OwnedArray<ParameterAttachment> stages;
    int columns {};
};

class PresetStep final : public Button {
public:
    explicit PresetStep(bool forward) :
            Button(forward ? "Next preset" : "Previous preset")
        ,   direction(forward ? 1.f : -1.f) {
        setTitle(getName());
        setComponentID(getName());
        setMouseCursor(MouseCursor::PointingHandCursor);
    }

    void paintButton(Graphics& g, bool hover, bool down) override {
        const auto centre = getLocalBounds().toFloat().getCentre();
        const float x = centre.x;
        const float y = centre.y;
        if (hover || down || hasKeyboardFocus(false)) {
            g.setColour(Chrome::text.withAlpha(down ? 0.18f : 0.09f));
            g.fillRoundedRectangle(-getX(), 0, getWidth() * 2, getHeight(), 12);
        }
        Path arrow;
        arrow.startNewSubPath(x - direction * 3, y - 5);
        arrow.lineTo(x + direction * 3, y);
        arrow.lineTo(x - direction * 3, y + 5);
        g.setColour(hover ? copper : Chrome::text);
        g.strokePath(arrow, PathStrokeType(1.6f, PathStrokeType::curved, PathStrokeType::rounded));
    }

private:
    const float direction;
};

class PresetName final : public TextButton {
public:
    void paintButton(Graphics& g, bool hover, bool down) override {
        g.setColour(hover || down || hasKeyboardFocus(false) ? copper : Chrome::text);
        g.setFont(Fonts::control());
        g.drawFittedText(getButtonText(), getLocalBounds().reduced(6, 0).withTrimmedRight(12),
                Justification::centredLeft, 1);
        g.fillPath(triangle());
    }

private:
    Path triangle() const {
        Path path;
        const float x = getWidth() - 10.f;
        path.addTriangle(x - 4, 10, x + 4, 10, x, 15);
        return path;
    }
};

class PresetBar final : public Component {
public:
    explicit PresetBar(Processor& processor) : effect(processor) {
        addAndMakeVisible(previous);
        addAndMakeVisible(next);
        addAndMakeVisible(name);
        previous.setBounds(0, 0, 26, 24);
        next.setBounds(26, 0, 26, 24);
        name.setTitle("Preset menu");
        name.setComponentID("Preset menu");
        name.setMouseCursor(MouseCursor::PointingHandCursor);
        Fonts::styleSelector(side);
        addAndMakeVisible(side);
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

    void resized() override {
        auto row = getLocalBounds().withTrimmedLeft(next.getRight() + 4);
        side.setBounds(row.removeFromRight(46));
        name.setBounds(row.withTrimmedRight(5));
    }

    void refresh() {
        name.setButtonText(effect.presetTitle());
        const String target = effect.comparing() ? "B" : "A";
        if (target != side.selectedValue()) {
            side.setSelectedValue(target);
        }
    }

    void paint(Graphics& g) override {
        g.setColour(Chrome::mutedText.withAlpha(0.2f));
        g.fillRoundedRectangle(0.f, 0.f, 52.f, 24.f, 12.f);
        g.setColour(Chrome::mutedText.withAlpha(0.45f));
        g.drawLine(26.f, 4.f, 26.f, 20.f);
    }

private:
    void step(int delta) {
        const int count = effect.getNumPrograms();
        effect.setCurrentProgram((effect.getCurrentProgram() + count + delta) % count);
    }

    void menu() {
        PopupMenu menu;
        menu.setLookAndFeel(&getLookAndFeel());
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
                                save ? "Could not write the preset." : "Choose a preset for " + safe->effect.getName(),
                                {}, safe.getComponent());
                    }
                });
    }

    Processor& effect;
    PresetStep previous { false };
    PresetStep next { true };
    PresetName name;
    PropertySegmentedSelector side {{
        { "A", "A", "compareA", "Compare A" },
        { "B", "B", "compareB", "Compare B" }
    }};
    std::unique_ptr<FileChooser> chooser;
};

// Discrete plot controls share the preset header.
class HeaderChoice {
public:
    HeaderChoice(AudioProcessorEditor& editor, RangedAudioParameter& parameter, const Control& control) :
            selector(options(control.choices))
        ,   attachment(parameter, [this, &editor, &control](float index) {
                selector.setSelectedValue(control.choices[roundToInt(index)]);
                editor.repaint();
            }) {
        Fonts::styleSelector(selector);
        editor.addAndMakeVisible(selector);
        selector.setSize(38 * control.choices.size(), 24);
        editor.addChildComponent(label);
        label.setText(control.name, dontSendNotification);
        label.setColour(Label::textColourId, Chrome::mutedText);
        label.setFont(Fonts::readout());
        label.setJustificationType(Justification::centredRight);
        selector.onChange = [this](const String&) {
            attachment.setValueAsCompleteGesture((float) selector.selectedIndex());
        };
        attachment.sendInitialUpdate();
    }

    void layoutBeside(Rectangle<int> space) { selector.setBounds(space); }

    void layout(Rectangle<int> space) {
        selector.setBounds(space.removeFromRight(selector.getWidth()));
        space.removeFromRight(5);
        label.setVisible(space.getWidth() >= 100);
        label.setBounds(space);
    }

private:
    static std::vector<PropertySegmentOption> options(const StringArray& choices) {
        std::vector<PropertySegmentOption> result;
        for (auto& choice : choices) {
            result.push_back({ choice, choice, choice, {} });
        }
        return result;
    }

    Label label;
    PropertySegmentedSelector selector;
    ParameterAttachment attachment;
};

class OutputMeter final : public Component {
public:
    OutputMeter() {
        setComponentID("outputMeter");
        setInterceptsMouseClicks(false, false);
    }

    bool barsOnly {};

    void update(float peak) {
        const float next = jmax(-60.f, level - 1.5f, Decibels::gainToDecibels(peak));
        if (next != level) {
            level = next;
            repaint();
        }
    }

    void paint(Graphics& g) override {
        const auto bounds = getLocalBounds();
        const bool stacked = getHeight() == dialHeight;
        const int x = stacked ? bounds.getCentreX() - 36 : 0;
        if (stacked) {
            g.setColour(Chrome::text);
            g.setFont(Fonts::caption());
            g.drawText("Output", bounds.withHeight(16), Justification::centred);
        }
        const int segments = barsOnly ? 25 : 18;
        for (int i = 0; i < segments; ++i) {
            g.setColour(i < (level + 60.f) * segments / 60 ? copper : Colour(0xff415261));
            g.fillRect(x + i * 4, bounds.getCentreY() - 4, 3, 8);
        }
        if (barsOnly) {
            return;
        }
        g.setFont(Fonts::readout());
        g.setColour(level > 0 ? copper : Chrome::text);
        g.drawText(level <= -60 ? "-inf dB" : String(level, 1) + " dB",
                stacked ? bounds.withHeight(16).withY(bounds.getCentreY() + 7) : bounds.withTrimmedLeft(73),
                stacked ? Justification::centred : Justification::centredRight);
    }

private:
    float level = -60;
};

class EffectLookAndFeel final : public LookAndFeel_V4 {
public:
    Font getPopupMenuFont() override { return Amaranth::mediumFont(16.f); }
    Font getTextButtonFont(TextButton&, int) override { return Amaranth::headingFont(16.f); }
    Font getAlertWindowTitleFont() override { return Fonts::title(); }
    Font getAlertWindowMessageFont() override { return Fonts::body(); }
    Font getAlertWindowFont() override { return Fonts::body(); }

    Rectangle<int> getTooltipBounds(const String& text, Point<int> point, Rectangle<int> parent) override {
        const auto layout = tooltip(text, (float) parent.getWidth());
        const int width = (int) std::ceil(layout.getWidth()) + 16;
        const int height = (int) std::ceil(layout.getHeight()) + 8;
        const int x = point.x + width + 16 <= parent.getRight() ? point.x + 16 : point.x - width - 12;
        const int y = point.y + height + 18 <= parent.getBottom() ? point.y + 18 : point.y - height - 8;
        return Rectangle<int>(x, y, width, height).constrainedWithin(parent);
    }

    void drawTooltip(Graphics& g, const String& text, int width, int height) override {
        const Rectangle<float> bounds((float) width, (float) height);
        g.setColour(findColour(TooltipWindow::backgroundColourId));
        g.fillRoundedRectangle(bounds, 4.f);
        tooltip(text, bounds.getWidth()).draw(g, bounds.reduced(8, 4));
    }

private:
    TextLayout tooltip(const String& text, float width) const {
        AttributedString message;
        message.append(text, Fonts::control(), findColour(TooltipWindow::textColourId));
        TextLayout layout;
        layout.createLayout(message, jmin(360.f, width - 16));
        return layout;
    }
};

class Editor final : public AudioProcessorEditor, private Timer {
public:
    explicit Editor(Processor& owner) :
            AudioProcessorEditor(owner)
        ,   effect(owner)
        ,   overlay(effect.createOverlay(*this))
        ,   presets(owner) {
        setLookAndFeel(&style);
        addAndMakeVisible(presets);
        addAndMakeVisible(meter);
        if (overlay) {
            addAndMakeVisible(*overlay);
        }
        if (headings) {
            addAndMakeVisible(*headings);
        }
        for (auto& c : effect.controls) {
            if (c.plotOnly) {
                if (!c.choices.isEmpty()) {
                    headerChoice = std::make_unique<HeaderChoice>(*this, *effect.state.getParameter(c.id), c);
                }
                continue;
            }
            auto* dial = dials.add(new Dial(*this, c, effect));
            dial->slider.onValueChange = [this] { repaint(graph()); };
        }
        if (headings) {
            headings->attachStages(effect, dials);
            meter.barsOnly = centred();
        }
        const int rows = (dials.size() + effect.columns - 1) / effect.columns;
        setSize(effect.editorWidth(), controlsTop() + rows * dialRowStride + 6);
        startTimerHz(24);
    }

    ~Editor() override { setLookAndFeel(nullptr); }

    void resized() override {
        if (compact()) {
            presets.setBounds(graph().getRight() - 210, 10, 210, 24);
            meter.setBounds(dialBounds(dials.size()));
        } else if (centred()) {
            meter.setBounds(graph().getRight() - 99, 0, 99, 44);
            constexpr int choiceWidth = 184;
            const int width = 260 + (headerChoice ? stageGap + choiceWidth : 0);
            auto row = getLocalBounds().withHeight(44).withSizeKeepingCentre(width, 24);
            presets.setBounds(row.removeFromLeft(260));
            if (headerChoice) {
                headerChoice->layoutBeside(row.removeFromRight(choiceWidth));
            }
        } else {
            meter.setBounds(graph().getRight() - 137, 0, 137, 44);
            presets.setBounds(meter.getX() - 256, 10, 247, 24);
        }
        if (headerChoice && !staged()) {
            constexpr int titleEnd = 88;
            headerChoice->layout({ titleEnd, 10, presets.getX() - 17 - titleEnd, 24 });
        }
        layoutDials();
    }

    void paint(Graphics& g) override {
        g.fillAll(Chrome::surface);
        if (centred()) {
            g.setColour(Colour(0xff1c232c));
            g.fillRect(0, 0, getWidth(), 44);
        }
        g.setColour(Chrome::text);
        g.setFont(Fonts::title());
        g.drawText(effect.getName(), 18, 0, 136, 44,
                Justification::centredLeft);
        if (compact() || !g.clipRegionIntersects(plotBounds())) {
            return;
        }
        const auto bounds = plotBounds().toFloat();
        static const auto paper = [] {
            const auto grain = Amaranth::makeGrainWash();
            Image tile(Image::RGB, grain.getWidth(), grain.getHeight(), false, SoftwareImageType());
            Graphics brush(tile);
            brush.fillAll(Chrome::canvasBackground);
            brush.setOpacity(0.22f);
            brush.drawImageAt(grain, 0, 0);
            return tile;
        }();
        g.setTiledImageFill(paper, 0, 0, 1.f);
        g.fillRect(bounds);
        if (centred()) {
            g.setColour(Colour(0xff303843));
            g.drawHorizontalLine(graph().getY(), 0, (float) getWidth());
        }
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

    bool centred() const { return staged() || effect.centredPresets(); }
    bool staged() const { return headings && headings->hasStages(); }

    Rectangle<int> plotBounds() const {
        return staged() ? graph().expanded(stageGap / 2, 0) : graph();
    }

    bool compact() const { return effect.plotHeight() == 0; }

    int controlsTop() const {
        return graph().getBottom() + (compact() ? 2 : staged() ? 5 : 8) + (groups ? groups->dialHeaderHeight() : 0);
    }

    void layoutDials() {
        if (overlay) {
            auto area = plotBounds();
            if (groups && !headings) {
                area.setBottom(dialRow(dials.size() - 1).getBottom());
            }
            overlay->setBounds(area);
        }
        if (headings) {
            headings->setBounds(graph().withHeight(headings->dialHeaderHeight()).withBottomY(controlsTop()));
        }
        for (int i = 0; i < dials.size(); ++i) {
            const int slot = effect.dialPosition(i);
            if (groups) {
                const auto placement = groups->placeDial(slot, groups->getLocalArea(this, dialRow(slot)));
                dials[i]->slider.setColour(Slider::rotarySliderFillColourId, placement.accent);
                dials[i]->setBounds(getLocalArea(groups, placement.bounds));
            } else {
                dials[i]->setBounds(dialBounds(slot));
            }
        }
    }

    Rectangle<int> dialRow(int slot) const {
        const int row = compact() ? 0 : slot / effect.columns;
        return graph().withY(controlsTop() + row * dialRowStride).withHeight(dialHeight);
    }

    Rectangle<int> dialBounds(int slot) const {
        const int columns = compact() ? dials.size() + 1 : effect.columns;
        const int row = slot / columns;
        const int col = slot % columns;
        const int cells = compact() ? columns : jmin(columns, dials.size() - row * columns);
        const auto area = dialRow(slot);
        const int width = jmin(area.getWidth(), cells * 144);
        const int left = area.getCentreX() - width / 2;
        const int x = left + width * col / cells;
        return area.withX(x).withWidth(left + width * (col + 1) / cells - x);
    }

    void timerCallback() override {
        presets.refresh();
        if (revision != effect.revision()) {
            revision = effect.revision();
            for (auto* dial : dials) {
                dial->bind(effect);
            }
            repaint();
        }
        meter.update(effect.peak.exchange(0));
    }

    Processor& effect;
    EffectLookAndFeel style;
    std::unique_ptr<Component> overlay;
    OwnedArray<Dial> dials;
    std::unique_ptr<DialHeadings> headings = effect.dialGroups.empty() ? nullptr : std::make_unique<DialHeadings>(effect.dialGroups);
    DialOverlay* const groups = headings ? headings.get() : dynamic_cast<DialOverlay*>(overlay.get());
    PresetBar presets;
    OutputMeter meter;
    std::unique_ptr<HeaderChoice> headerChoice;
    int revision {};
    TooltipWindow tooltips { this };
};

AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }

}
