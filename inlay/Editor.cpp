#include "Waveform.h"
#include "Array/Buffer.h"
#include "UI/Properties/PropertySegmentedSelector.h"
#include "UI/Properties/RotaryDial.h"

namespace Inlay {

using namespace juce;
using namespace Amaranth::Properties;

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
        ,   mode({ { "Cycles", "cycles" }, { "Resample", "resample" } })
        ,   playback(*synth.cycles, [this](float v) {
                mode.setSelectedValue(v > .5f ? "cycles" : "resample");
                cross.setVisible(v > .5f);
                repaint();
            }) {
        style.apply(synth.light);
        setLookAndFeel(&style);
        setOpaque(true);
        for (auto* control : { &open, &folder, &apply, &cancel, &undo, &redo, &play, &fit, &smaller, &larger, &automap }) {
            addAndMakeVisible(control);
        }
        addAndMakeVisible(map.view);
        addAndMakeVisible(wave);
        addAndMakeVisible(mode);
        addAndMakeVisible(tune);
        addAndMakeVisible(skin);
        skin.addItemList({ "Fold", "Mesa" }, 1);
        skin.setSelectedId(synth.light ? 2 : 1, dontSendNotification);
        skin.onChange = [this] { setSkin(skin.getSelectedId() == 2); };
        mode.onChange = [this](const String& value) { playback.setValueAsCompleteGesture(value == "cycles" ? 1.f : 0.f); };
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
        replacing = paths.size() > 1 || File(paths[0]).isDirectory();
        savedSelection = selection;
        savedScroll = map.view.getViewPositionX();
        savedZoom = (float) map.getWidth() / map.view.getWidth();
        loading = std::make_shared<std::atomic<bool>>(false);
        warning = "Analysing...";
        refresh();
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
        skin.setSelectedId(light ? 2 : 1, dontSendNotification);
        style.apply(light);
        sendLookAndFeelChange();
        refresh();
    }

    void resized() override {
        auto top = getLocalBounds().removeFromTop(54).reduced(14, 0);
        output.setBounds(top.removeFromRight(116).reduced(0, 4));
        top.removeFromRight(10);
        top.removeFromRight(54);
        skin.setBounds(top.removeFromRight(84).reduced(0, 13));
        top.removeFromRight(10);
        for (auto* b : { &redo, &undo, &folder, &open }) {
            b->setBounds(top.removeFromRight(68).reduced(2, 13));
        }
        auto body = getLocalBounds().withTrimmedTop(54);
        map.view.setBounds(body.removeFromBottom(207).reduced(12, 3));
        map.zoom(1.f);
        auto strip = body.removeFromBottom(46).reduced(12, 9);
        strip.removeFromLeft(76);
        for (auto* b : { &smaller, &larger, &fit }) {
            b->setBounds(strip.removeFromLeft(40).reduced(1, 0));
        }
        automap.setBounds(strip.removeFromRight(86));
        tune.setBounds(strip.removeFromRight(92));
        strip.removeFromRight(42);
        for (auto* menu : { &high, &low, &root }) {
            menu->setBounds(strip.removeFromRight(78).reduced(3, 0));
            strip.removeFromRight(44);
        }
        side = body.removeFromRight(252);
        auto panel = side.reduced(16, 10);
        panel.removeFromTop(30);
        mode.setBounds(panel.removeFromTop(33));
        auto dials = panel.removeFromBottom(75);
        for (auto& dial : envelope) {
            dial.setBounds(dials.removeFromLeft(55).withTrimmedTop(14));
        }
        panel.removeFromBottom(34);
        cross.setBounds(panel.removeFromBottom(32).withTrimmedLeft(78));
        blend = panel.reduced(0, 9);
        auto title = body.removeFromTop(44).reduced(12, 8);
        play.setBounds(title.removeFromLeft(55));
        apply.setBounds(title.removeFromRight(86));
        cancel.setBounds(title.removeFromRight(72).reduced(4, 0));
        timing = body.removeFromBottom(36).reduced(15, 0);
        wave.setBounds(body.withTrimmedRight(3));
    }

    void paint(Graphics& g) override {
        const auto& theme = style.theme;
        g.fillAll(theme.surface);
        g.setColour(theme.rulerSurface);
        g.fillRect(0, 0, getWidth(), 54);
        g.setColour(theme.divider);
        g.fillRect(side.getX() - 3, side.getY(), 3, side.getHeight());
        g.fillRect(0, side.getBottom(), getWidth(), 3);
        g.setColour(theme.master);
        g.setFont(theme.boldFont(25.f));
        g.drawText("Inlay", 16, 0, 76, 54, Justification::centredLeft);
        g.setColour(theme.text);
        g.setFont(theme.boldFont(17.f));
        g.drawText(current.name, 101, 0, open.getX() - 112, 54, Justification::centredLeft);
        g.drawText("Playback", side.getX() + 16, side.getY() + 8, 180, 30, Justification::centredLeft);
        g.drawText("Amp envelope", side.getX() + 16, envelope[0].getY() - 48, 200, 30, Justification::centredLeft);
        g.drawText("Key map", 13, smaller.getY(), 76, 28, Justification::centredLeft);
        g.setFont(theme.boldFont(15.f));
        for (auto& dial : envelope) {
            g.drawText(dial.getName().substring(0, 1), dial.getX(), dial.getY() - 16, 55, 18, Justification::centred);
        }
        paintBlend(g);
        g.setColour(theme.mutedText);
        g.setFont(FontOptions(14.f));
        for (auto* field : std::initializer_list<Component*> { &root, &low, &high, &tune }) {
            g.drawText(field->getName(), field->getX() - 45, field->getY(), 40, 28, Justification::centredRight);
        }
        g.drawText("Output", output.getX() - 54, 0, 54, 54, Justification::centred);
        if (auto* z = selected()) {
            const auto rate = z->sample->rate;
            if (rate > 0) {
                g.drawText("Start   " + String(z->start / rate, 3) + " s      End   " + String(z->end / rate, 3)
                        + " s", timing, Justification::centredLeft);
                g.drawText("Duration   " + String((z->end - z->start) / rate, 3) + " s", timing, Justification::centredRight);
            }
        }
        g.setFont(theme.boldFont(15.f));
        g.setColour(warning.isEmpty() ? theme.text : theme.copper);
        const int right = cancel.isVisible() ? cancel.getX() : side.getX();
        g.drawText(warning.isNotEmpty() ? warning : title(), 78, 54, right - 88, 44, Justification::centredLeft);
    }

    bool keyPressed(const KeyPress& key) override {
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
    void paintBlend(Graphics& g) {
        const auto& theme = style.theme;
        const auto area = blend.toFloat();
        g.setColour(theme.canvasBackground);
        g.fillRoundedRectangle(area, 4.f);
        const float width = cross.isVisible() ? (float) cross.getValue() * .01f : 0.f;
        const float span = area.getWidth() * .36f;
        g.setColour(theme.copper.withAlpha(.18f));
        g.fillRect(area.withSizeKeepingCentre(width * span, area.getHeight()));
        for (int i : { -1, 1 }) {
            Path trace;
            const float start = i < 0 ? -area.getWidth() * .5f : -width * span * .5f;
            const float end = i < 0 ? width * span * .5f : area.getWidth() * .5f;
            constexpr int points = 85;
            float values[points], harmonic[points];
            const float delta = (end - start) / (points - 1);
            const float radians = MathConstants<float>::twoPi / span;
            Buffer<float> wavelet(values, points), overtone(harmonic, points);
            overtone.ramp(2 * radians * start + (i == 1 ? width : 0.f), 2 * radians * delta).sin();
            wavelet.ramp(radians * start, radians * delta).sin().addProduct(overtone, .28f);
            for (int j = 0; j < points; ++j) {
                const float x = start + delta * j;
                const Point<float> point(area.getCentreX() + x, area.getCentreY() - values[j] * area.getHeight() * .32f);
                if (j == 0) {
                    trace.startNewSubPath(point);
                } else {
                    trace.lineTo(point);
                }
            }
            g.setColour(i < 0 || !cross.isVisible() ? theme.master : theme.copper);
            g.strokePath(trace, PathStrokeType(1.8f));
        }
        g.setColour(theme.text);
        g.setFont(FontOptions(14.f));
        g.drawText(cross.isVisible() ? "Crossfade" : "Duration follows pitch",
                cross.getBounds().translated(-78, 0).withWidth(cross.isVisible() ? 78 : 215), Justification::centredLeft);
    }

    void bind(Slider& slider, AudioParameterFloat* parameter) {
        addAndMakeVisible(slider);
        slider.setName(parameter->getName(32));
        slider.setTooltip(slider.getName());
        slider.setSliderStyle(&slider == &cross ? Slider::LinearHorizontal : Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle(&slider == &output || &slider == &cross ? Slider::TextBoxRight : Slider::TextBoxBelow,
                false, &slider == &cross ? 56 : 55, 18);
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
        tune.setTextBoxStyle(Slider::TextBoxLeft, false, 50, 24);
        tune.setRange(-99, 99, 1);
        tune.setTextValueSuffix(" ct");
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
        play.onStateChange = [this] {
            if (auto* z = selected()) {
                synth.audition = play.isDown() ? z->root | (z->velocity << 7) : -1;
            }
        };
        smaller.onClick = [this] { map.zoom(.67f); };
        larger.onClick = [this] { map.zoom(1.5f); };
        fit.onClick = [this] { map.zoom(0.f); };
        automap.onClick = [this] { remap(); };
        map.select = [this](int index) {
            selection = index;
            refresh();
        };
        map.changed = wave.changed = [this] { changed(); };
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
                remap();
            }
        };
        low.onChange = [this] { split(true); };
        high.onChange = [this] { split(false); };
    }

    void split(bool lower) {
        if (auto* z = selected()) {
            int i = selection;
            const int direction = lower ? -1 : 1;
            while (isPositiveAndBelow(i, (int) current.zones.size()) && current.zones[i].root == z->root) {
                i += direction;
            }
            current.split(lower ? i + 1 : i, lower ? low.getSelectedItemIndex() : high.getSelectedId());
            changed();
        }
    }

    void remap() {
        if (auto* z = selected()) {
            const auto source = z->sample;
            current.map();
            auto it = std::find_if(current.zones.begin(), current.zones.end(),
                    [&](const Zone& item) { return item.sample == source; });
            selection = (int) (it - current.zones.begin());
            changed();
            map.update(selection, true);
        }
    }

    void choose(bool directory) {
        const int relink = !directory && selected() && !selected()->sample->audio.getNumSamples() ? selection : -1;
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
            if (!current.zones[i].sample->audio.getNumSamples()) {
                selection = i;
                warning.clear();
                break;
            }
        }
        refresh(true);
    }

    void travel(std::vector<Instrument>& from, std::vector<Instrument>& to) {
        to.push_back(synth.snapshot(warning, version));
        current = std::move(from.back());
        from.pop_back();
        selection = (int) current.zones.size() / 2;
        synth.publish(current);
        version = synth.revision.load();
        refresh(true);
    }

    void commit() {
        if (past.size() >= 12) {
            past.erase(past.begin());
        }
        past.push_back(synth.snapshot(warning, version));
        future.clear();
        pending = false;
        warning.clear();
        synth.publish(current);
        version = synth.revision.load();
        refresh();
    }

    void changed() {
        if (pending) {
            synth.preview(current);
            refresh();
        } else {
            commit();
        }
    }

    Zone* selected() {
        return current.zones.empty() ? nullptr : &current.zones[selection];
    }

    String title() {
        if (auto* zone = selected()) {
            String name = zone->sample->file.getFileName();
            if (!zone->sample->audio.getNumSamples()) {
                return "Missing " + name;
            }
            if (zone->review) {
                name += "    Check root";
            }
            if (pending) {
                name += replacing ? "    Replace map?" : "    Update map?";
            }
            return name;
        }
        return {};
    }

    void refresh(bool reveal = false) {
        auto* zone = selected();
        mode.setColour(PropertySegmentedSelector::trackColourId, style.theme.insetBackground);
        mode.setColour(PropertySegmentedSelector::selectionColourId, style.theme.areaSelection);
        mode.setColour(PropertySegmentedSelector::labelColourId, style.theme.text);
        map.update(selection, reveal);
        wave.setZone(zone);
        if (zone) {
            root.setSelectedId(zone->root + 1, dontSendNotification);
            low.setSelectedId(zone->low + 1, dontSendNotification);
            high.setSelectedId(zone->high + 1, dontSendNotification);
            tune.setValue(zone->tune, dontSendNotification);
        } else {
            for (auto* menu : { &root, &low, &high }) {
                menu->setSelectedId(0, dontSendNotification);
            }
        }
        for (auto* field : std::initializer_list<Component*> { &root, &low, &high, &tune, &automap, &play }) {
            field->setEnabled(zone && !loading);
        }
        map.view.setEnabled(!loading);
        wave.setEnabled(!loading);
        const bool missing = zone && !zone->sample->audio.getNumSamples();
        open.setButtonText(missing ? "Relink..." : "Files...");
        cancel.setVisible(pending || loading);
        apply.setVisible(pending);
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
        const auto* z = selected();
        const float position = z && note >= z->low && note <= z->high ? synth.playback.cursor.load() : -1.f;
        if (position != wave.cursor) {
            wave.cursor = position;
            wave.repaint();
        }
    }

    Processor& synth;
    Style style;
    Instrument current;
    std::vector<Instrument> past, future;
    int selection {}, version {}, lastNote = -1;
    bool pending {}, replacing {};
    int savedSelection {}, savedScroll {};
    float savedZoom = 1.f;
    String warning;
    KeyMap map;
    Waveform wave;
    Rectangle<int> side, timing, blend;
    TextButton open { "Files..." }, folder { "Folder..." }, play { "Play" };
    TextButton undo { "Undo" }, redo { "Redo" }, cancel { "Cancel" }, apply { "Apply map" };
    TextButton smaller { "-" }, larger { "+" }, fit { "Fit" }, automap { "Auto-map" };
    ComboBox root { "Root" }, low { "Low" }, high { "High" }, skin { "Skin" };
    Slider envelope[4], output, cross, tune;
    PropertySegmentedSelector mode;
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
