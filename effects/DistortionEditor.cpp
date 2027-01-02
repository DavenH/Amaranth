#include <Binary/Gradients.h>
#include <Inter/CurveReshapeStrategy.h>
#include <Midi/CanvasChromePalette.h>

#include "DistortionControls.h"
#include "GainEditor.h"
#include "ShaperInputMeter.h"

namespace Effects {

namespace {

namespace Chrome = Amaranth::CanvasChromePalette;
const Colour filteredInk(0xbfff9eb3);

struct Axes {
    Rectangle<float> area;
    float minimum;

    Point<float> point(const Knot& p) const {
        return { area.getX() + area.getWidth() * p.x, jmap(p.y, minimum, 1.f, area.getBottom(), area.getY()) };
    }

    Knot knot(Point<float> p) const {
        return { jlimit(0.f, 1.f, (p.x - area.getX()) / area.getWidth()),
                jlimit(minimum, 1.f, jmap(p.y, area.getBottom(), area.getY(), minimum, 1.f)) };
    }

    int hit(const Contour& points, Point<float> p) const {
        float best = 10;
        int found = -1;
        for (int i = 0; i < (int) points.size(); ++i) {
            const float distance = p.getDistanceFrom(point(points[i]));
            if (distance < best) {
                found = i;
                best = distance;
            }
        }
        return found;
    }
};

class ImpulseGain final : public GainEditor {
public:
    ImpulseGain(Processor& owner, DistortionState& state) :
            GainEditor(owner)
        ,   curves(state) {
        setComponentID("irGain");
    }

    void paint(Graphics& g) override {
        auto current = shape();
        drawGain(g, current, scale(current));
    }

    int samples {};

private:
    TailEnvelope shape() const override { return curves.gain(); }
    void replace(TailEnvelope next) override { curves.replaceGain(std::move(next)); }
    Rectangle<float> plotArea() const override { return Plot::axes(getLocalBounds().toFloat(), 32); }
    String gainTitle() const override { return "Impulse gain (dB)"; }
    String timeLabel(double time) const override { return String(roundToInt(time * samples)) + " samples"; }

    DistortionState& curves;
};

class DistortionEditor final : public Component, public FileDragAndDropTarget {
public:
    DistortionEditor(Processor& owner, DistortionState& state, Component& editor) :
            effect(owner)
        ,   curves(state)
        ,   gain(owner, state)
        ,   input(state.input)
        ,   controls(editor) {
        setComponentID("contours");
        addChildComponent(gain);
        addAndMakeVisible(controls);
        addChildComponent(input);
        controls.attach(owner, [this] {
            input.setVisible(controls.shaperOn());
            gain.setAlpha(controls.impulseOn() ? 1.f : 0.42f);
            repaint();
        });
        controls.view.onChange = [this](const String& view) { showGain(view == "gain"); };
        controls.open.onClick = [this] { chooseFile(); };
        controls.fit.onClick = [this] {
            auto model = curves.snapshot();
            if (model.fit(length())) {
                showGain(false);
                commit(std::move(model));
            } else {
                AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon, "Fit curve", "No signal in this interval.");
            }
        };
        controls.reset.onClick = [this] {
            auto model = curves.snapshot();
            if (model.modelled) {
                model.modelled = false;
                showGain(true);
            } else {
                showGain(false);
                model.gain = TailEnvelope::flat();
                model.imported.reset();
                model.body = DistortionModel().body;
            }
            commit(std::move(model));
        };
    }

    void resized() override {
        controls.setBounds(getLocalBounds().removeFromTop(stageHeaderHeight));
        input.setBounds(getLocalBounds().removeFromLeft(roundToInt(divider())));
        gain.setBounds(roundToInt(divider()), stageHeaderHeight, getWidth() - roundToInt(divider()), 232);
    }

    bool isInterestedInFileDrag(const StringArray& files) override { return files.size() == 1; }

    void filesDropped(const StringArray& files, int, int) override {
        if (!files.isEmpty()) {
            load(File(files[0]));
        }
    }

    void paint(Graphics& g) override {
        const int edit = effect.revision();
        const float cut = effect.state.getRawParameterValue("cut")->load();
        const int samples = length();
        if (edit != cachedEdit || cachedCut != cut || cachedLength != samples) {
            updatePreview(curves.snapshot(), cut, samples);
            cachedEdit = edit;
        }
        auto right = getLocalBounds().withTrimmedTop(stageHeaderHeight);
        const auto left = right.removeFromLeft(roundToInt(divider()));
        shaperPlot.paint(g, left, controls.shaperOn(), [this](Graphics& pen) {
            drawShaper(pen);
        });
        impulsePlot.paint(g, right, controls.impulseOn(), [this](Graphics& pen) { paintImpulse(pen); });
    }

    void paintImpulse(Graphics& g) const {
        const auto a = axes(false).area;
        drawSampleGrid(g, a);
        drawWaveform(g, a);
        drawResponse(g);
    }

    void drawSampleGrid(Graphics& g, Rectangle<float> a) const {
        Plot graph { g, a, a };
        g.setGradientFill(backdrop);
        g.fillRect(a);
        graph.grid(32, 16, 4, 4);
        for (int i = 0; i <= 8; ++i) {
            const float x = a.getX() + a.getWidth() * i / 8;
            g.setColour(Chrome::mutedText);
            g.drawVerticalLine(roundToInt(x), a.getBottom(), a.getBottom() + 3);
            graph.tick(String(cachedLength * i / 8) + (i == 8 ? " smp" : ""), x);
        }
        g.setColour(Chrome::mutedText.withAlpha(0.55f));
        g.drawHorizontalLine(roundToInt(a.getCentreY()), a.getX(), a.getRight());
        if (!gain.isVisible()) {
            for (int i = -2; i <= 2; ++i) {
                graph.label(String(i * 0.5f, 1), a.getX() - 17, a.getCentreY() - i * a.getHeight() / 4);
            }
        }
    }

    void drawWaveform(Graphics& g, Rectangle<float> a) const {
        {
            Graphics::ScopedSaveState clip(g);
            g.reduceClipRegion(a.getSmallestIntegerContainer().expanded(1));
            if (imported && modelled && !gain.isVisible()) {
                drawSamples(g, imported->audio, Chrome::navigationAccent.withAlpha(0.4f));
            }
            if (!gain.isVisible() && !impulse.isEmpty()) {
                drawModel(g, a);
            }
            if (gain.isVisible() || imported || cachedCut > 0 || !cachedGain.unity()) {
                drawSamples(g, ir.audio, filteredInk);
            }
        }
        if (!gain.isVisible() && (!imported || modelled)) {
            drawPoints(g, cachedBody, false);
        }
    }

    void mouseMove(const MouseEvent& e) override {
        const bool left = isLeft(e.position);
        const auto axis = axes(left);
        const auto model = curves.snapshot();
        if (!left && model.direct()) {
            setMouseCursor(MouseCursor::NormalCursor);
            return;
        }
        const int index = axis.hit(left ? model.shape : model.body, e.position);
        setMouseCursor(index >= 0 ? MouseCursor::DraggingHandCursor
                : axis.area.contains(e.position) ? MouseCursor::CrosshairCursor : MouseCursor::NormalCursor);
    }

    void mouseDown(const MouseEvent& e) override {
        leftEdit = isLeft(e.position);
        const auto axis = axes(leftEdit);
        if (!axis.area.expanded(9).contains(e.position)) {
            return;
        }
        auto model = curves.snapshot();
        if (!leftEdit && model.direct()) {
            return;
        }
        auto& points = leftEdit ? model.shape : model.body;
        int index = axis.hit(points, e.position);
        if (e.mods.isPopupMenu()) {
            if (index > 0 && index + 1 < (int) points.size()) {
                points.erase(points.begin() + index);
                commit(std::move(model));
            }
            return;
        }
        if (index < 0) {
            const auto p = axis.knot(e.position);
            auto pos = std::lower_bound(points.begin(), points.end(), p.x, [](auto& k, float x) { return k.x < x; });
            if (points.size() >= 64 || pos == points.begin() || pos == points.end()
                    || pos->x - p.x < 0.002f || p.x - (pos - 1)->x < 0.002f) {
                return;
            }
            index = (int) (pos - points.begin());
            points.insert(pos, p);
            commit(model);
        }
        (leftEdit ? shaperPlot : impulsePlot).invalidate();
        active = index;
        original = points[index];
        down = e.position;
        repaint();
    }

    void mouseDrag(const MouseEvent& e) override {
        auto model = curves.snapshot();
        if (!leftEdit && model.direct()) {
            return;
        }
        auto& points = leftEdit ? model.shape : model.body;
        if (!isPositiveAndBelow(active, (int) points.size())) {
            return;
        }
        const auto delta = (e.position - down) * (e.mods.isShiftDown() ? 0.1f : 1.f);
        auto& p = points[active];
        if (e.mods.isAltDown()) {
            p.sharpness = CurveReshapeStrategy::applySharpnessDelta(original.sharpness, -delta.y / 100);
        } else {
            const auto axis = axes(leftEdit);
            const auto next = axis.knot(axis.point(original) + delta);
            if (active > 0 && active + 1 < (int) points.size()) {
                p.x = jlimit(points[active - 1].x + 0.001f, points[active + 1].x - 0.001f, next.x);
            }
            if (!leftEdit || active > 0) {
                p.y = next.y;
            }
        }
        commit(std::move(model));
    }

    void mouseUp(const MouseEvent&) override {
        (leftEdit ? shaperPlot : impulsePlot).invalidate();
        active = -1;
        repaint();
    }

    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override {
        if (wheel.isInertial || std::abs(wheel.deltaY) <= std::abs(wheel.deltaX)) {
            return;
        }
        auto model = curves.snapshot();
        const bool left = isLeft(e.position);
        if (!left && model.direct()) {
            return;
        }
        auto& points = left ? model.shape : model.body;
        const int index = axes(left).hit(points, e.position);
        if (index >= 0) {
            auto& s = points[index].sharpness;
            s = CurveReshapeStrategy::applySharpnessDelta(s, 0.4f * wheel.deltaY);
            commit(std::move(model));
        }
    }

private:
    // Cache the two plots separately at device scale. A knob drag needs
    // fresh ink only when it changes the curve or the impulse.
    struct Pane {
        Image image;
        bool valid {};

        void invalidate() { valid = false; }

        template<class Paint>
        void paint(Graphics& g, Rectangle<int> area, bool enabled, Paint draw) {
            if (!g.clipRegionIntersects(area)) {
                return;
            }
            const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
            const auto pixels = area.withZeroOrigin() * scale;
            if (image.getBounds() != pixels) {
                image = Image(Image::ARGB, pixels.getWidth(), pixels.getHeight(), true, SoftwareImageType());
                valid = false;
            }
            if (!valid) {
                image.clear(pixels);
                Graphics pen(image);
                pen.addTransform(AffineTransform::scale(scale));
                pen.setOrigin(-area.getX(), -area.getY());
                draw(pen);
                valid = true;
            }
            Graphics::ScopedSaveState save(g);
            g.setOpacity(enabled ? 1.f : 0.42f);
            g.drawImage(image, area.toFloat(), RectanglePlacement::stretchToFit);
        }
    };

    void showGain(bool show) {
        controls.view.setSelectedValue(show ? "gain" : "wave");
        gain.setVisible(show);
        impulsePlot.invalidate();
        repaint();
    }

    int length() const {
        return DistortionModel::samples((int) effect.state.getRawParameterValue("length")->load());
    }

    float divider() const { return getWidth() * 0.5f; }
    bool isLeft(Point<float> p) const { return p.x < divider(); }

    Axes axes(bool left) const {
        const auto bounds = getLocalBounds().toFloat().withTrimmedTop(stageHeaderHeight);
        const float split = divider();
        if (left) {
            return { Plot::axes(bounds.withWidth(split), 32), 0 };
        }
        return { Plot::axes(bounds.withTrimmedLeft(split), 32).withHeight(208), -1 };
    }

    Rectangle<float> spectrum() const {
        return axes(false).area.withBottom((float) getHeight() - 16).withTop(axes(false).area.getBottom() + 24);
    }

    void updatePreview(const DistortionModel& model, float cut, int samples) {
        if (cachedShape != model.shape) {
            WaveshaperTransfer table;
            model.transfer(table);
            const auto a = axes(true);
            transfer.clear();
            transfer.startNewSubPath(a.point({ 0, 0 }));
            float values[513];
            Buffer<float> lookup(values, 513);
            lookup.ramp(0.5f, 1.f / 1024);
            table.applyLookup(lookup);
            for (int i = 1; i <= 512; ++i) {
                transfer.lineTo(a.point({ i / 512.f, values[i] }));
            }
            cachedShape = model.shape;
            shaperPlot.invalidate();
        }
        if (model.body == cachedBody && imported == model.imported && cut == cachedCut
                && cachedLength == samples && model.modelled == modelled && model.gain.points == cachedGain.points) {
            return;
        }
        if (model.direct() && (model.imported != imported || modelled)) {
            showGain(true);
        }
        controls.fit.setTooltip("Fit an editable curve to the first " + String(samples) + " samples");
        cachedGain = model.gain;
        cachedLength = samples;
        modelled = model.modelled;
        controls.fit.setEnabled(model.imported != nullptr);
        controls.reset.setButtonText(modelled ? "Use file" : "Reset IR");
        cachedCut = cut;
        if (model.direct()) {
            impulse.clear();
        } else if (cachedBody != model.body || impulse.isEmpty()) {
            updateBody(model);
        }
        cachedBody = model.body;
        imported = model.imported;
        updateImpulse(model, cut);
        impulsePlot.invalidate();
    }

    void updateBody(const DistortionModel& model) {
        const auto b = axes(false);
        float samples[513];
        model.bodyPreview({ samples, 513 });
        impulse.clear();
        impulse.startNewSubPath(b.point({ 0, samples[0] }));
        for (int i = 1; i <= 512; ++i) {
            impulse.lineTo(b.point({ i / 512.f, samples[i] }));
        }
    }

    void updateImpulse(const DistortionModel& model, float cut) {
        std::vector<float> decibels;
        model.impulse(ir, cachedLength, cut, &decibels);
        gain.samples = cachedLength;
        const float peak = ir.displayPeak;
        if (peak > 1.e-7f) {
            ir.audio.applyGain(1.f / peak);
        }
        updateResponse(decibels, ir.rate);
    }

    void updateResponse(const std::vector<float>& decibels, double rate) {
        const auto s = spectrum();
        upperHz = jmin(20000.f, (float) rate / 2);
        response.clear();
        const float factor = std::pow(upperHz / 20, 1.f / 512);
        // Read the same response vertically behind the waveform as in Cycle's IR panel.
        static const auto ramp = PNGImageFormat::loadFrom(Gradients::burntalum_png, Gradients::burntalum_pngSize);
        const auto area = axes(false).area;
        backdrop = ColourGradient(Colours::transparentBlack, 0, area.getBottom(),
                Colours::transparentBlack, 0, area.getY(), false);
        double hz = 20;
        for (int i = 0; i <= 512; ++i) {
            const int count = (int) decibels.size();
            const float position = jlimit(0.f, (float) count - 1, (float) (hz * 2 * count / rate) - 1);
            const int bin = (int) position;
            const float db = jmap(position - bin, decibels[bin], decibels[jmin(bin + 1, count - 1)]);
            if (i % 4 == 0) {
                const float level = jlimit(0.f, 1.f, 1.f + db / 48);
                const auto colour = ramp.getPixelAt(roundToInt(level * (ramp.getWidth() - 1)), 0);
                backdrop.addColour(i / 512., colour.withAlpha(0.18f));
            }
            const Point<float> point(s.getX() + i * s.getWidth() / 512, s.getY() - db * s.getHeight() / 48);
            if (i == 0) {
                response.startNewSubPath(point);
            } else {
                response.lineTo(point);
            }
            hz *= factor;
        }
    }

    void drawShaper(Graphics& g) const {
        const auto a = axes(true).area;
        Plot graph { g, a, getLocalBounds().toFloat() };
        graph.grid(36, 32, 9, 8);
        g.setColour(Chrome::mutedText.withAlpha(0.5f));
        g.drawLine(a.getX(), a.getBottom(), a.getRight(), a.getY());
        graph.trace(transfer, a.getBottom());
        for (int i = 0; i <= 4; ++i) {
            const float unit = i * 0.25f;
            const String label = String(unit, 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".");
            graph.tick(label, a.getX() + a.getWidth() * unit);
            graph.label(label, a.getX() - 17, a.getBottom() - a.getHeight() * unit - (i == 0 ? 3.f : 0.f));
        }
        drawPoints(g, cachedShape, true);
    }

    void drawModel(Graphics& g, Rectangle<float> area) const {
        const auto axis = axes(false);
        Path fill = impulse;
        fill.lineTo(area.getRight(), area.getCentreY());
        fill.lineTo(area.getX(), area.getCentreY());
        fill.closeSubPath();
        ColourGradient shade(Colour(0x99e2e8ef), 0, area.getY(), Colour(0x99e2e8ef), 0, area.getBottom(), false);
        shade.addColour(0.5, Colour(0x18e2e8ef));
        g.setGradientFill(shade);
        g.fillPath(fill);
        g.setColour(Chrome::text.withAlpha(0.20f));
        for (size_t i = 1; i < cachedBody.size(); ++i) {
            g.drawLine({ axis.point(cachedBody[i - 1]), axis.point(cachedBody[i]) });
        }
        g.setColour(Chrome::text.withAlpha(0.88f));
        g.strokePath(impulse, PathStrokeType(1.35f));
    }

    void drawPoints(Graphics& g, const Contour& points, bool left) const {
        const auto axis = axes(left);
        const auto a = axis.area;
        const bool filtered = !left && (imported || cachedCut > 0 || !cachedGain.unity());
        String text = filtered ? "Processed IR" : "";
        for (int i = 0; i < (int) points.size(); ++i) {
            const bool hot = left == leftEdit && active == i;
            const auto& p = points[i];
            Plot::intercept(g, axis.point(p), hot ? Colours::white : Colour(0xffffaa64), hot ? 4 : 3);
            if (hot) {
                const String position = left ? String(p.x, 3) : String(roundToInt(p.x * cachedLength)) + " samples";
                text = position + "   " + String(p.y, 3) + "   Sharpness " + String(roundToInt(p.sharpness * 100)) + "%";
            }
        }
        g.setFont(FontOptions(12.f));
        g.setColour(filtered && (active < 0 || leftEdit) ? filteredInk : Chrome::text);
        g.drawText(text, a.toNearestInt().reduced(8, 5).removeFromTop(16),
                left ? Justification::centredLeft : Justification::centredRight);
    }

    void drawSamples(Graphics& g, const AudioBuffer<float>& audio, Colour colour) const {
        const auto b = axes(false);
        const int width = (int) b.area.getWidth();
        const int count = jmin(cachedLength, audio.getNumSamples());
        g.setColour(colour);
        if (cachedLength <= 4 * width) {
            Path line;
            line.startNewSubPath(b.point({ 0, audio.getSample(0, 0) }));
            for (int i = 1; i < count; ++i) {
                line.lineTo(b.point({ i / (float) cachedLength, audio.getSample(0, i) }));
            }
            g.strokePath(line, PathStrokeType(1.35f));
            return;
        }
        for (int x = 0; x < width; ++x) {
            const int start = x * cachedLength / width;
            if (start >= count) {
                break;
            }
            const int end = jmin(count, (x + 1) * cachedLength / width);
            // Include the preceding endpoint to join steep changes across pixels.
            const int from = jmax(0, start - 1);
            const auto range = audio.findMinMax(0, from, end - from);
            g.drawVerticalLine(roundToInt(x + b.area.getX()), b.point({ 0, range.getEnd() }).y,
                    b.point({ 0, range.getStart() }).y + 1);
        }
    }

    void drawResponse(Graphics& g) const {
        const auto s = spectrum();
        Plot graph { g, s, getLocalBounds().toFloat() };
        graph.frequencyGrid(upperHz);
        for (int row = 0; row <= 12; ++row) {
            g.setColour(Plot::gridColour(row % 3 == 0));
            g.drawHorizontalLine(roundToInt(s.getY() + row * s.getHeight() / 12), s.getX(), s.getRight());
        }
        for (int db : { 0, -24, -48 }) {
            graph.label(String(db), s.getX() - 17, s.getY() - s.getHeight() * db / 48);
        }
        graph.trace(response, s.getBottom());
        graph.label("IR (dB)", s.getRight() - 30, s.getBottom() - 12);
    }

    void commit(DistortionModel model) {
        curves.replace(std::move(model));
        effect.modelChanged();
        repaint();
    }

    void chooseFile() {
        chooser = std::make_unique<FileChooser>("Load an impulse", File(), "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                [safe = SafePointer<DistortionEditor>(this)](const FileChooser& dialog) {
                    if (safe && dialog.getResult() != File()) {
                        safe->load(dialog.getResult());
                    }
                });
    }

    void load(File file) {
        auto model = curves.snapshot();
        if (model.importFile(file)) {
            auto* ir = effect.state.getParameter("ir");
            ir->beginChangeGesture();
            ir->setValueNotifyingHost(1);
            ir->endChangeGesture();
            commit(std::move(model));
        } else {
            AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, "Impulse", "Choose a non-silent audio file.");
        }
    }

    Processor& effect;
    DistortionState& curves;
    Pane shaperPlot;
    Pane impulsePlot;
    int cachedEdit = -1;
    ImpulseGain gain;
    TailEnvelope cachedGain;
    ShaperInputMeter input;
    DistortionControls controls;
    ColourGradient backdrop;
    std::unique_ptr<FileChooser> chooser;
    bool leftEdit {};
    int active = -1;
    Point<float> down;
    Knot original {};
    Contour cachedShape;
    Contour cachedBody;
    std::shared_ptr<const Impulse> imported;
    Impulse ir;
    int cachedLength {};
    bool modelled {};
    float cachedCut = -1;
    float upperHz {};
    Path transfer;
    Path impulse;
    Path response;
};

}

std::unique_ptr<Component> createDistortionEditor(Processor& effect, DistortionState& state, Component& editor) {
    return std::make_unique<DistortionEditor>(effect, state, editor);
}

}
