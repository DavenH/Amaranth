#include "Waveform.h"
#include "EnvelopeEditor.h"
#include "UI/Properties/PropertySegmentedSelector.h"
#include "UI/Properties/RotaryDial.h"
#include "UI/ToolbarIcons.h"

namespace Inlay {

using namespace juce;
using namespace Amaranth::Properties;
using Amaranth::Toolbar::Icon;
using Amaranth::Toolbar::IconButton;

class Style final : public LookAndFeel_V4 {
public:
    void apply(bool light) {
        theme = Amaranth::InstrumentTheme(light);
        setColour(TextButton::buttonColourId, theme.raisedSurface);
        setColour(TextButton::textColourOffId, theme.text);
        setColour(ComboBox::backgroundColourId, theme.insetBackground);
        setColour(ComboBox::textColourId, theme.text);
        setColour(ComboBox::arrowColourId, theme.text);
        setColour(ComboBox::outlineColourId, Colours::transparentBlack);
        setColour(PopupMenu::backgroundColourId, theme.surface);
        setColour(PopupMenu::textColourId, theme.text);
        setColour(PopupMenu::highlightedBackgroundColourId, theme.areaSelection);
        setColour(PopupMenu::highlightedTextColourId, theme.text);
        setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour(Slider::textBoxTextColourId, theme.text);
        setColour(Slider::trackColourId, theme.master);
        setColour(Slider::thumbColourId, theme.master);
        setColour(Slider::backgroundColourId, theme.border);
        setColour(Label::textColourId, theme.text);
    }

    void drawRotarySlider(Graphics& g, int x, int y, int w, int h, float value, float, float, Slider& dial) override {
        const auto box = Rectangle<int>(x, y, w, h).toFloat();
        paintRotaryDial(g, box.withSizeKeepingCentre(42.f, 42.f), value,
                (float) dial.valueToProportionOfLength(dial.getDoubleClickReturnValue()),
                { theme.border, theme.master, theme.text, theme.raisedSurface, theme.strongBorder, theme.text },
                dial.isMouseOverOrDragging() || dial.hasKeyboardFocus(true));
    }

    Amaranth::InstrumentTheme theme;
};

class Editor final :
        public AudioProcessorEditor
    ,   public FileDragAndDropTarget
    ,   private Timer {
public:
    explicit Editor(Processor& processor) :
            AudioProcessorEditor(processor)
        ,   synth(processor)
        ,   map(processor, current, style.theme)
        ,   wave(style.theme)
        ,   curve(processor, style.theme)
        ,   skin({ { "Light", "light" }, { "Dark", "dark" } })
        ,   playback(*synth.cycles, [this](float) { updatePlayback(); }) {
        style.apply(synth.light);
        setLookAndFeel(&style);
        setOpaque(true);
        setWantsKeyboardFocus(true);
        for (auto* control : std::initializer_list<TextButton*> {
                &open, &folder, &apply, &cancel, &review, &undo, &redo, &play, &fit, &smaller, &larger, &automap }) {
            control->setMouseClickGrabsKeyboardFocus(false);
            addAndMakeVisible(control);
        }
        addAndMakeVisible(map.view);
        addAndMakeVisible(wave);
        addAndMakeVisible(curve);
        addAndMakeVisible(mode);
        addAndMakeVisible(tune);
        addAndMakeVisible(skin);
        skin.setName("Appearance");
        mode.setMouseClickGrabsKeyboardFocus(false);
        skin.setSelectedValue(synth.light ? "light" : "dark");
        skin.onChange = [this](const String& value) { setSkin(value == "light"); };
        mode.onClick = [this] { playback.setValueAsCompleteGesture(mode.getToggleState() ? 1.f : 0.f); };
        setupParameters();
        playback.sendInitialUpdate();
        setupEditing();
        setResizeLimits(940, 635, 1800, 1100);
        setResizable(true, true);
        setSize(1010, 680);
        reload();
        startTimerHz(30);
    }

    ~Editor() override {
        stopTimer();
        cancelJob();
        if (pending) {
            String ignored;
            synth.preview(synth.snapshot(ignored, version));
        }
        setLookAndFeel(nullptr);
    }

    bool isInterestedInFileDrag(const StringArray& paths) override {
        return !pending && !loading && !paths.isEmpty();
    }

    void filesDropped(const StringArray& paths, int, int) override {
        import(paths, {});
    }

    bool import(const StringArray& paths, Range<int> region, int relink = -1) {
        if (!isInterestedInFileDrag(paths)) {
            return false;
        }
        beginJob("Analysing...");
        worker.addJob([safe = SafePointer<Editor>(this), paths, region, relink, flag = loading, base = current] {
            auto job = std::make_shared<Import>();
            job->load(paths, base, *flag, region, relink);
            MessageManager::callAsync([safe, job, flag] {
                if (safe && !flag->load()) {
                    safe->stage(*job);
                }
            });
        });
        return true;
    }

    void setSkin(bool light) {
        synth.light = light;
        skin.setSelectedValue(light ? "light" : "dark");
        style.apply(light);
        sendLookAndFeelChange();
        refresh();
    }

    void resized() override {
        auto body = getLocalBounds().withTrimmedTop(54);
        auto grid = body.removeFromBottom(207 + (getHeight() - 635) / 3).reduced(12, 3);
        axis = grid.removeFromLeft(30);
        map.layout(grid);
        auto strip = body.removeFromBottom(46).reduced(12, 9);
        strip.removeFromLeft(76);
        smaller.setBounds(strip.removeFromLeft(30));
        larger.setBounds(strip.removeFromLeft(30));
        fit.setBounds(strip.removeFromLeft(40));
        automap.setBounds(strip.removeFromRight(86));
        tune.setBounds(strip.removeFromRight(116));
        strip.removeFromRight(42);
        for (auto* menu : { &high, &low, &root }) {
            menu->setBounds(strip.removeFromRight(74).reduced(3, 0));
            strip.removeFromRight(44);
        }
        review.setBounds(strip.removeFromRight(116).translated(-12, 0));
        side = body.removeFromRight(302);
        auto top = getLocalBounds().removeFromTop(54).reduced(16, 0);
        auto tools = top.reduced(0, 13).withTrimmedLeft(78);
        open.setBounds(tools.removeFromLeft(30));
        folder.setBounds(tools.removeFromLeft(30));
        auto history = tools.withSizeKeepingCentre(60, 28).withCentre(top.getCentre());
        undo.setBounds(history.removeFromLeft(30));
        redo.setBounds(history);
        skin.setBounds(tools.withRight(side.getX() - 16).removeFromRight(102));
        auto confirmation = top.withSizeKeepingCentre(158, 28).constrainedWithin(tools.withRight(skin.getX() - 12));
        cancel.setBounds(confirmation.removeFromLeft(72).reduced(4, 0));
        apply.setBounds(confirmation);
        output.setBounds(top.removeFromRight(116).reduced(0, 4));

        auto panel = side.reduced(16, 10);
        panel.removeFromTop(32);
        cross.setBounds(panel.removeFromBottom(32).withTrimmedLeft(78));
        panel.removeFromBottom(4);
        auto settings = panel.removeFromBottom(30);
        blend = settings.removeFromRight(72);
        mode.setBounds(settings.withTrimmedRight(8));
        panel.removeFromBottom(14);
        auto dials = panel.removeFromBottom(75).withTrimmedTop(14).toFloat();
        const float column = dials.getWidth() / std::size(envelope);
        for (auto& dial : envelope) {
            dial.setBounds(dials.removeFromLeft(column).toNearestIntEdges());
        }
        curve.setBounds(panel.withTrimmedBottom(10));
        auto title = body.removeFromTop(44).reduced(12, 8);
        play.setBounds(title.removeFromLeft(30));
        sampleGain.setBounds(title.removeFromRight(116));
        title.removeFromRight(58);
        maximum.setBounds(title.removeFromRight(60));
        title.removeFromRight(16);
        minimum.setBounds(title.removeFromRight(60));
        timing = body.removeFromBottom(36).reduced(15, 0);
        wave.setBounds(body.withTrimmedRight(3));
    }

    void paint(Graphics& g) override {
        const auto& theme = style.theme;
        g.fillAll(theme.surface);
        g.setColour(theme.rulerSurface);
        g.fillRect(0, 0, getWidth(), 54);
        g.setColour(theme.divider);
        g.fillRect(81, 13, 1, 28);
        g.fillRect(side.getX() - 2, 10, 1, 34);
        g.fillRect(side.getX() - 3, side.getY(), 3, side.getHeight());
        g.fillRect(0, side.getBottom(), getWidth(), 3);
        g.setColour(theme.master);
        g.setFont(theme.boldFont(25.f));
        g.drawText("Inlay", 16, 0, 76, 54, Justification::centredLeft);
        g.setColour(theme.text);
        g.setFont(theme.boldFont(17.f));
        const int nameX = folder.getRight() + 14;
        const int nameEnd = cancel.isVisible() ? cancel.getX() : undo.getX();
        g.drawText(current.name, nameX, 0, nameEnd - nameX - 14, 54, Justification::centredLeft);
        g.drawText("Amp envelope", curve.getX(), side.getY() + 8, 200, 30, Justification::centredLeft);
        g.drawText("Key map", 13, smaller.getY(), 76, 28, Justification::centredLeft);
        g.setFont(theme.boldFont(15.f));
        for (auto& dial : envelope) {
            g.drawText(dial.getName().substring(0, 1), dial.getBounds().translated(0, -16).withHeight(18),
                    Justification::centred);
        }
        paintBlend(g);
        g.setColour(theme.mutedText);
        g.setFont(FontOptions(14.f));
        for (auto* field : std::initializer_list<Component*> { &root, &low, &high, &tune }) {
            g.drawText(field->getName(), field->getX() - 45, field->getY(), 40, 28, Justification::centredRight);
        }
        g.drawText("Output", output.getX() - 64, 0, 60, 54, Justification::centredRight);
        g.drawText("Gain", sampleGain.getX() - 42, 54, 38, 44, Justification::centred);
        g.drawText("Velocity", minimum.getX() - 64, 54, 58, 44, Justification::centredRight);
        g.drawHorizontalLine(minimum.getBounds().getCentreY(), minimum.getRight() + 4.f, maximum.getX() - 4.f);
        g.setFont(FontOptions(12.f));
        for (int velocity : { 1, 64, 127 }) {
            const int y = (127 - velocity) * (map.velocityHeight() - 14) / 126;
            g.drawText(String(velocity), axis.getX(), axis.getY() + y, 24, 14, Justification::centredRight);
        }
        if (auto* z = selected()) {
            const auto rate = z->sample->rate;
            if (rate > 0) {
                const double interval = z->sample->frames / (8. * rate);
                const Font digits(FontOptions(Font::getDefaultMonospacedFontName(), 14.f, Font::plain));
                const auto time = [&](int frame) { return Waveform::trimLabel(frame / rate, interval); };
                const int width = GlyphArrangement::getStringWidthInt(digits, time(z->sample->frames)) + 2;
                auto readout = [&](Rectangle<int> box, const String& label, int frame) {
                    g.setFont(FontOptions(14.f));
                    g.drawText(label, box, Justification::centredLeft);
                    g.setFont(digits);
                    g.drawText(time(frame), box.removeFromRight(width), Justification::centredRight);
                };
                auto row = timing;
                readout(row.removeFromLeft(36 + width), "Start", z->start);
                row.removeFromLeft(24);
                readout(row.removeFromLeft(30 + width), "End", z->end);
                readout(row.removeFromRight(60 + width), "Duration", z->end - z->start);
            }
        }
        g.setFont(theme.boldFont(15.f));
        const int right = minimum.getX() - 64;
        auto caption = Rectangle<int>(52, 54, right - 62, 44);
        if (pending) {
            const auto actionText = consequence();
            const int width = GlyphArrangement::getStringWidthInt(g.getCurrentFont(), actionText) + 2;
            g.setColour(theme.copper);
            g.drawText(actionText, caption.removeFromRight(width), Justification::centredRight);
            caption.removeFromRight(12);
        }
        g.setColour(warning.isEmpty() ? theme.text : theme.copper);
        g.drawText(warning.isNotEmpty() ? warning : title(), caption, Justification::centredLeft);
    }

    bool keyPressed(const KeyPress& key) override {
        if (auto* focus = getCurrentlyFocusedComponent(); dynamic_cast<TextEditor*>(focus) && isParentOf(focus)) {
            return false;
        }
        if (key == KeyPress::spaceKey && play.isEnabled()) {
            play.onClick();
            return true;
        }
        if (key.getModifiers().isCommandDown() && !key.getModifiers().isAltDown()
                && (key.getKeyCode() == 'Z' || key.getKeyCode() == 'z')) {
            auto& button = key.getModifiers().isShiftDown() ? redo : undo;
            if (!button.isEnabled()) {
                return false;
            }
            button.onClick();
            return true;
        }
        if (key == KeyPress::escapeKey && cancel.isVisible()) {
            discard();
            return true;
        }
        if (key == KeyPress::returnKey && apply.isVisible()) {
            commit();
            return true;
        }
        return false;
    }

private:
    void updatePlayback() {
        const auto* z = selected();
        const bool available = !z || !z->sample->periods.empty();
        const bool cycles = available && synth.cycles->get();
        mode.setEnabled(available);
        mode.setToggleState(cycles, dontSendNotification);
        cross.setVisible(cycles);
        cross.setEnabled(cycles);
        repaint(side);
    }

    void paintCrossfade(Graphics& g, Rectangle<float> plot, float overlap) const {
        const auto& theme = style.theme;
        const float start = .5f * (1.f - overlap);
        const auto fade = plot.withSizeKeepingCentre(plot.getWidth() * overlap, plot.getHeight());
        const float top = plot.getY();
        const float bottom = plot.getBottom();
        g.setColour(theme.text.withAlpha(.16f));
        g.drawHorizontalLine(roundToInt(plot.getCentreY()), plot.getX(), plot.getRight());
        if (overlap > 0.f) {
            g.drawVerticalLine(roundToInt(fade.getX()), top, bottom);
            g.drawVerticalLine(roundToInt(fade.getRight()), top, bottom);
        }

        Path outgoing, incoming;
        outgoing.startNewSubPath(plot.getX(), top);
        outgoing.lineTo(fade.getX(), top);
        incoming.startNewSubPath(fade.getX(), bottom);
        const int steps = overlap > 0.f ? 64 : 1;
        for (int i = 1; i <= steps; ++i) {
            const float u = i / (float) steps;
            const float x = fade.getX() + u * fade.getWidth();
            const float offset = cycleMix(start + u * overlap, overlap) * plot.getHeight();
            outgoing.lineTo(x, top + offset);
            incoming.lineTo(x, bottom - offset);
        }
        incoming.lineTo(plot.getRight(), top);

        auto drawGain = [&](Path& curve, float edge, Colour colour) {
            g.setColour(colour);
            g.strokePath(curve, PathStrokeType(2.f, PathStrokeType::curved, PathStrokeType::rounded));
            curve.lineTo(edge, bottom);
            curve.closeSubPath();
            g.setGradientFill(ColourGradient(colour.withAlpha(.32f), edge, top,
                    colour.withAlpha(.05f), edge, bottom, false));
            g.fillPath(curve);
        };
        drawGain(outgoing, plot.getX(), theme.master);
        drawGain(incoming, plot.getRight(), theme.copper);
    }

    void paintBlend(Graphics& g) {
        const auto& theme = style.theme;
        if (cross.isVisible()) {
            g.setColour(theme.canvasBackground);
            g.fillRoundedRectangle(blend.toFloat(), 4.f);
            paintCrossfade(g, blend.toFloat().reduced(4.f, 5.f), (float) cross.getValue() * .01f);
        }
        g.setColour(theme.text);
        g.setFont(FontOptions(14.f));
        const String description = mode.isEnabled() ? "Duration follows pitch" : "No stable pitch detected";
        g.drawText(cross.isVisible() ? String("Crossfade") : description,
                cross.getBounds().translated(-78, 0).withWidth(cross.isVisible() ? 78 : 215), Justification::centredLeft);
    }

    void bind(Slider& slider, AudioParameterFloat* parameter) {
        addAndMakeVisible(slider);
        slider.setName(parameter->getName(32));
        slider.setSliderStyle(&slider == &cross ? Slider::LinearHorizontal : Slider::RotaryVerticalDrag);
        const bool beside = &slider == &output || &slider == &cross;
        slider.setTextBoxStyle(beside ? Slider::TextBoxRight : Slider::TextBoxBelow, false, beside ? 56 : 66, 18);
        attachments.push_back(std::make_unique<SliderParameterAttachment>(*parameter, slider));
        slider.setTextValueSuffix(" " + parameter->getLabel());
    }

    void setupParameters() {
        bind(envelope[0], synth.attack);
        bind(envelope[1], synth.decay);
        bind(envelope[2], synth.sustain);
        bind(envelope[3], synth.release);
        bind(output, synth.gain);
        bind(cross, synth.overlap);
        cross.onValueChange = [this] { repaint(blend); };
        tune.setName("Tune");
        tune.setSliderStyle(Slider::IncDecButtons);
        tune.setTextBoxStyle(Slider::TextBoxLeft, false, 76, 24);
        tune.setRange(-99, 99, 1);
        tune.textFromValueFunction = [](double value) { return centText(roundToInt(value)); };
        tune.updateText();
        tune.setChangeNotificationOnlyOnRelease(true);
        tune.onValueChange = [this] {
            if (auto* z = selected()) {
                z->tune = roundToInt(tune.getValue());
                changed();
            }
        };
    }

    void setupEditing() {
        open.onClick = [this] { choose(false); };
        folder.onClick = [this] { choose(true); };
        apply.onClick = [this] { commit(); };
        cancel.onClick = [this] { discard(); };
        undo.onClick = [this] { travel(past, future); };
        redo.onClick = [this] { travel(future, past); };
        setupLayers();
        setupAudition();
        setupMap();
    }

    void setupLayers() {
        addAndMakeVisible(sampleGain);
        sampleGain.setName("Sample gain");
        sampleGain.setSliderStyle(Slider::IncDecButtons);
        sampleGain.setIncDecButtonsMode(Slider::incDecButtonsDraggable_Vertical);
        sampleGain.setTextBoxStyle(Slider::TextBoxLeft, false, 76, 24);
        sampleGain.setTextValueSuffix(" dB");
        sampleGain.setRange(-60., 12., .1);
        sampleGain.setChangeNotificationOnlyOnRelease(true);
        sampleGain.onValueChange = [this] {
            if (auto* zone = selected()) {
                zone->gainDb = (float) sampleGain.getValue();
                changed();
            }
        };
        for (auto* menu : { &minimum, &maximum }) {
            addAndMakeVisible(menu);
            for (int i = 1; i <= 127; ++i) {
                menu->addItem(String(i), i);
            }
            menu->onChange = [this, menu] {
                if (selected() && menu->getSelectedId() > 0) {
                    current.setVelocity(selection, menu == &minimum, menu->getSelectedId());
                    changed();
                }
            };
        }
        map.velocityMoved = [this] { showVelocities(); };
    }

    void showVelocities() {
        auto* zone = selected();
        minimum.setSelectedId(zone ? zone->velocityEdge(true) : 0, dontSendNotification);
        maximum.setSelectedId(zone ? zone->velocityEdge(false) : 0, dontSendNotification);
    }

    void setupAudition() {
        wave.trimMoved = [this] {
            repaint(timing);
        };
        wave.listen = [this](int frame) {
            if (auto* z = selected()) {
                synth.playback.enqueue({ Audition::Play, (uint8_t) z->root, (uint8_t) z->velocityEdge(false), frame });
            }
        };
        play.setTooltip({});
        play.onClick = [this] {
            if (synth.playback.auditioning.load()) {
                synth.playback.enqueue({ Audition::Stop });
            } else {
                wave.listen(0);
            }
        };
    }

    void setupMap() {
        smaller.setTooltip({});
        larger.setTooltip({});
        map.zoomChanged = [this](bool canReduce, bool canEnlarge) {
            smaller.setEnabled(canReduce);
            fit.setEnabled(canReduce);
            larger.setEnabled(canEnlarge);
        };
        smaller.onClick = [this] { map.zoom(.67f); };
        larger.onClick = [this] { map.zoom(1.5f); };
        fit.onClick = [this] { map.zoom(0.f); };
        automap.onClick = [this] { remap(Instrument::Splits::Midpoints); };
        review.onClick = [this] {
            if (auto* z = selected(); z && z->review) {
                z->review = false;
                changed();
            } else if (reviewIndex >= 0) {
                selection = reviewIndex;
                refresh(true);
                if (root.isShowing()) {
                    root.grabKeyboardFocus();
                }
            }
        };
        map.select = [this](int index) {
            selection = index;
            refresh();
        };
        map.changed = [this] { changed(); };
        wave.changed = [this] { finishTrim(); };
        for (auto* menu : { &root, &low, &high }) {
            addAndMakeVisible(menu);
            for (int i = 0; i < 128; ++i) {
                menu->addItem(noteName(i), i + 1);
            }
        }
        root.onChange = [this] {
            if (auto* z = selected()) {
                z->root = root.getSelectedItemIndex();
                z->review = false;
                remap(Instrument::Splits::Preserve);
            }
        };
        low.onChange = [this] { split(true); };
        high.onChange = [this] { split(false); };
    }

    void split(bool lower) {
        if (auto* z = selected()) {
            const int note = (lower ? low : high).getSelectedItemIndex();
            if (note != (lower ? z->low : z->high) && current.choices(selection, lower).contains(note)) {
                current.split(current.boundary(selection, lower), note + (lower ? 0 : 1));
                changed();
            }
        }
    }

    void remap(Instrument::Splits splits) {
        if (auto* z = selected()) {
            const auto source = z->sample;
            current.map(splits);
            const int previous = selection;
            auto it = std::find_if(current.zones.begin(), current.zones.end(),
                    [&](const Zone& item) { return item.sample == source; });
            selection = (int) (it - current.zones.begin());
            changed(previous);
            map.update(selection, true);
        }
    }

    void choose(bool directory) {
        const int relink = !directory && selected() && !selected()->sample->frames ? selection : -1;
        const int flags = FileBrowserComponent::openMode | (directory ? FileBrowserComponent::canSelectDirectories
                : FileBrowserComponent::canSelectFiles | (relink >= 0 ? 0 : FileBrowserComponent::canSelectMultipleItems));
        chooser = std::make_unique<FileChooser>(directory ? "Import folder" : "Import samples");
        chooser->launchAsync(flags, [safe = SafePointer<Editor>(this), relink, original = version](const FileChooser& dialog) {
            StringArray paths;
            for (const auto& file : dialog.getResults()) {
                paths.add(file.getFullPathName());
            }
            if (safe && !paths.isEmpty() && safe->synth.revision.load() == original) {
                safe->import(paths, {}, relink);
            }
        });
    }

    void beginJob(const String& status) {
        if (!pending) {
            savedSelection = selection;
            savedScroll = map.view.getViewPositionX();
            savedZoom = (float) map.getWidth() / map.view.getWidth();
        }
        loading = std::make_shared<std::atomic<bool>>(false);
        warning = status;
        refresh();
    }

    void finishTrim() {
        auto& zone = *selected();
        if (!zone.sample->streamed() || zone.sample->attackStart() == zone.start) {
            changed();
            return;
        }
        beginJob({});
        worker.addJob([safe = SafePointer<Editor>(this), source = zone.sample, start = zone.start, flag = loading] {
            auto cached = source->withAttack(start);
            MessageManager::callAsync([safe, cached, flag] {
                if (safe && !flag->load()) {
                    safe->applyTrim(cached);
                }
            });
        });
    }

    void applyTrim(const std::shared_ptr<const Sample>& cached) {
        loading.reset();
        if (version != synth.revision.load()) {
            reload();
            return;
        }
        auto& zone = *selected();
        if (!cached) {
            zone.start = zone.sample->attackStart();
            warning = "Cannot read " + zone.sample->file.getFileName();
            refresh();
            return;
        }
        if (imported.lock() == zone.sample) {
            imported = cached;
        }
        zone.sample = cached;
        changed();
    }

    void cancelJob() {
        if (loading) {
            *loading = true;
            loading.reset();
        }
    }

    void stage(Import& job) {
        loading.reset();
        if (version != synth.revision.load()) {
            reload();
            return;
        }
        warning = job.error;
        if (warning.isEmpty()) {
            pending = true;
            current = std::move(job.result);
            selection = job.selection;
            action = job.action;
            originalRoot = selected()->root;
            imported = selected()->sample;
            synth.preview(current);
        }
        refresh(true);
    }

    void discard() {
        cancelJob();
        pending = false;
        current = synth.snapshot(warning, version);
        synth.preview(current);
        selection = jmin(savedSelection, jmax(0, (int) current.zones.size() - 1));
        refresh();
        map.zoom(savedZoom * map.view.getWidth() / jmax(1, map.getWidth()));
        map.view.setViewPosition(savedScroll, 0);
    }

    void reload() {
        cancelJob();
        pending = false;
        past.clear();
        future.clear();
        current = synth.snapshot(warning, version);
        selection = (int) current.zones.size() / 2;
        for (int i = 0; i < (int) current.zones.size(); ++i) {
            if (!current.zones[i].sample->frames) {
                selection = i;
                warning.clear();
                break;
            }
        }
        refresh(true);
    }

    struct Edit {
        Instrument instrument;
        int selection;
    };

    void travel(std::vector<Edit>& from, std::vector<Edit>& to) {
        to.push_back({ std::move(current), selection });
        current = std::move(from.back().instrument);
        selection = from.back().selection;
        from.pop_back();
        warning.clear();
        synth.publish(current);
        version = synth.revision.load();
        refresh(true);
    }

    void commit(int previous = -1) {
        if (past.size() >= 12) {
            past.erase(past.begin());
        }
        const int before = pending ? savedSelection : previous < 0 ? selection : previous;
        past.push_back({ synth.snapshot(warning, version), before });
        future.clear();
        pending = false;
        warning.clear();
        synth.publish(current);
        version = synth.revision.load();
        refresh();
    }

    void changed(int previous = -1) {
        if (pending) {
            synth.preview(current);
            refresh();
        } else {
            commit(previous);
        }
    }

    Zone* selected() {
        return current.zones.empty() ? nullptr : &current.zones[selection];
    }

    String title() {
        if (auto* zone = selected()) {
            const auto name = zone->sample->file.getFileName();
            return zone->sample->frames ? name : "Missing " + name;
        }
        return {};
    }

    String consequence() const {
        switch (action) {
            case Import::Action::ReplaceMap: return "Replace map?";
            case Import::Action::Relink:     return "Relink " + noteName(originalRoot) + "?";
            case Import::Action::Replace:    return "Replace " + noteName(originalRoot) + "?";
            case Import::Action::Add:        return "Add " + noteName(addedRoot) + "?";
        }
        return {};
    }

    void setChoices(ComboBox& menu, bool lower) {
        const auto range = current.choices(selection, lower);
        for (int note = 0; note < 128; ++note) {
            menu.setItemEnabled(note + 1, range.contains(note));
        }
        menu.setEnabled(!loading && range.getLength() > 1);
    }

    void updateReview() {
        reviewIndex = -1;
        const auto added = pending && action == Import::Action::Add ? imported.lock() : nullptr;
        for (int i = 0; i < (int) current.zones.size(); ++i) {
            const auto& z = current.zones[i];
            if (z.review && (reviewIndex < 0 || i == selection)) {
                reviewIndex = i;
            }
            if (added && z.sample == added) {
                addedRoot = z.root;
            }
        }
        review.setVisible(!loading && reviewIndex >= 0);
        if (reviewIndex >= 0) {
            const String verb = reviewIndex == selection ? "Accept " : "Review ";
            review.setButtonText(verb + noteName(current.zones[reviewIndex].root));
            review.setName(review.getButtonText());
            review.setTitle(review.getButtonText());
            review.setColour(TextButton::textColourOffId, style.theme.copper);
        }
    }

    void refresh(bool reveal = false) {
        auto* zone = selected();
        updateReview();
        updatePlayback();
        play.setColour(TextButton::textColourOffId, style.theme.master);
        apply.setColour(TextButton::buttonColourId, style.theme.areaSelection);
        mode.setColour(ToggleButton::textColourId, style.theme.text);
        mode.setColour(ToggleButton::tickColourId, style.theme.master);
        mode.setColour(ToggleButton::tickDisabledColourId, style.theme.mutedText);
        skin.setColour(PropertySegmentedSelector::trackColourId, style.theme.insetBackground);
        skin.setColour(PropertySegmentedSelector::selectionColourId, style.theme.areaSelection);
        skin.setColour(PropertySegmentedSelector::labelColourId, style.theme.text);
        map.update(selection, reveal);
        wave.setZone(zone);
        showVelocities();
        sampleGain.setValue(zone ? zone->gainDb : 0., dontSendNotification);
        for (auto* menu : { &minimum, &maximum }) {
            const auto range = zone ? current.velocityChoices(selection, menu == &minimum) : Range<int>();
            menu->setEnabled(range.getLength() > 1 && !loading);
            for (int i = 1; i <= 127; ++i) {
                menu->setItemEnabled(i, range.contains(i));
            }
        }
        if (zone) {
            setChoices(low, true);
            setChoices(high, false);
            root.setSelectedId(zone->root + 1, dontSendNotification);
            low.setSelectedId(zone->low + 1, dontSendNotification);
            high.setSelectedId(zone->high + 1, dontSendNotification);
            tune.setValue(zone->tune, dontSendNotification);
        } else {
            low.setEnabled(false);
            high.setEnabled(false);
            for (auto* menu : { &root, &low, &high }) {
                menu->setSelectedId(0, dontSendNotification);
            }
        }
        for (auto* field : std::initializer_list<Component*> { &root, &tune, &sampleGain, &automap }) {
            field->setEnabled(zone && !loading);
        }
        map.view.setEnabled(!loading);
        wave.setEnabled(!loading);
        const bool missing = zone && !zone->sample->frames;
        play.setEnabled(zone && !loading && !missing);
        open.show(missing ? Icon::Relink : Icon::SampleFiles);
        cancel.setVisible(pending || loading);
        apply.setVisible(pending && !loading);
        undo.setVisible(!cancel.isVisible());
        redo.setVisible(!cancel.isVisible());
        open.setEnabled(!pending && !loading);
        folder.setEnabled(open.isEnabled());
        undo.setEnabled(!past.empty() && open.isEnabled());
        redo.setEnabled(!future.empty() && open.isEnabled());
        repaint();
    }

    void timerCallback() override {
        if (version != synth.revision.load()) {
            reload();
        }
        const int note = synth.playback.playing.load();
        if (note != lastNote) {
            map.showNote(note);
            lastNote = note;
        }
        const bool auditioning = synth.playback.auditioning.load();
        if (auditioning != wasAuditioning) {
            play.show(auditioning ? Icon::Stop : Icon::Play);
            play.setTooltip({});
            wasAuditioning = auditioning;
        }
        const float position = selection == synth.playback.playingZone.load() ? synth.playback.cursor.load() : -1.f;
        if (position != wave.cursor) {
            wave.cursor = position;
            wave.repaint();
        }
    }

    Processor& synth;
    Style style;
    Instrument current;
    std::vector<Edit> past, future;
    int selection {}, version {}, lastNote = -1;
    bool pending {}, wasAuditioning {};
    Import::Action action {};
    std::weak_ptr<const Sample> imported;
    int originalRoot {}, addedRoot {}, reviewIndex = -1;
    int savedSelection {}, savedScroll {};
    float savedZoom = 1.f;
    String warning;
    KeyMap map;
    Waveform wave;
    EnvelopeEditor curve;
    Rectangle<int> side, timing, blend, axis;
    IconButton open { Icon::SampleFiles }, folder { Icon::SampleFolder };
    TextButton cancel { "Cancel" }, apply { "Apply map" }, review;
    TextButton fit { "Fit" }, automap { "Auto-map" };
    IconButton undo { Icon::Undo }, redo { Icon::Redo }, play { Icon::Play };
    IconButton smaller { Icon::ZoomOut }, larger { Icon::ZoomIn };
    ComboBox root { "Root" }, low { "Low" }, high { "High" };
    ComboBox minimum { "Minimum velocity" }, maximum { "Maximum velocity" };
    Slider envelope[4], output, cross, tune, sampleGain;
    ToggleButton mode { "Timestretch" };
    PropertySegmentedSelector skin;
    ParameterAttachment playback;
    std::vector<std::unique_ptr<SliderParameterAttachment>> attachments;
    std::unique_ptr<FileChooser> chooser;
    std::shared_ptr<std::atomic<bool>> loading;
    ThreadPool worker { 1 };
};

bool Processor::stage(const String& file, Range<int> range) {
    auto* editor = dynamic_cast<Editor*>(getActiveEditor());
    return editor && editor->import({ file }, range);
}

void Processor::setLight(bool value) {
    light = value;
    if (auto* editor = dynamic_cast<Editor*>(getActiveEditor())) {
        editor->setSkin(value);
    }
}

AudioProcessorEditor* Processor::createEditor() {
    return new Editor(*this);
}

}
