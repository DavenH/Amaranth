#include <Midi/CanvasChromePalette.h>
#include <UI/Properties/PropertySegmentedSelector.h>
#include <UI/Properties/PropertyControls.h>

#include "TailEditor.h"
#include <ReverbAssets.h>

namespace Effects {

namespace Curve = Amaranth::ControlCurve;
namespace Chrome = Amaranth::CanvasChromePalette;
using Amaranth::Properties::PropertySegmentedSelector;

void drawImpulse(Graphics& g, TailState& tail, Rectangle<float> a, float duration, double rate, bool compact) {
    Plot graph { g, a, a };
    graph.grid(64, compact ? 12 : 36, 8, 6);
    Image image;
    {
        const ScopedLock guard(tail.lock);
        image = tail.spectrum ? tail.preview.spectrum : tail.preview.density;
    }
    if (image.isValid()) {
        g.setOpacity(1.f);
        g.drawImage(image, a, RectanglePlacement::stretchToFit);
    }
    for (int i = 0; i <= 8; ++i) {
        graph.tick(String(duration * i / 8, 2) + " s", a.getX() + a.getWidth() * i / 8);
    }
    if (tail.spectrum) {
        const double upper = jmin(20000., rate / 2.);
        for (int hz : { 31, 100, 300, 1000, 3000, 10000, 20000 }) {
            if (hz <= upper && (!compact || hz == 31 || hz == 300 || hz == 3000 || hz == 20000)) {
                const float portion = (float) (std::log(hz / 31.) / std::log(upper / 31.));
                graph.label(hz >= 1000 ? String(hz / 1000) + "k" : String(hz),
                        a.getRight() + 20, a.getBottom() - portion * a.getHeight());
            }
        }
    }
}

namespace {

struct Scale {
    Rectangle<float> area;
    float low;
    float high;

    Point<float> position(const TailEnvelope& shape, const TailPoint& point) const {
        return { area.getX() + (float) point.time * area.getWidth(),
                jmap(shape.ordinate(point.db), low, high, area.getBottom(), area.getY()) };
    }

    float level(const TailEnvelope& shape, float y) const {
        const float value = jmap(y, area.getBottom(), area.getY(), low, high);
        return shape.decibels(jlimit(low, high, value));
    }
};

struct Target {
    int index = -1;
    Curve::Hit segment = Curve::Hit::None;

    bool point() const { return index >= 0 && segment == Curve::Hit::None; }
};

class TailEditor final : public Component {
public:
    TailEditor(Processor& processor, TailState& model, Component& editor) :
            effect(processor)
        ,   tail(model)
        ,   mesh(createTailMeshEditor(effect, tail, editor)) {
        addChildComponent(*mesh);
        editor.addAndMakeVisible(tool);
        tool.onChange = [this](const String& value) {
            const bool editing = value == "mesh";
            mesh->setVisible(editing);
            mode.setVisible(!editing);
            if (editing) {
                view.setSelectedValue("spectrum", sendNotificationSync);
            }
            repaint();
        };
        editor.addAndMakeVisible(view);
        editor.addAndMakeVisible(mode);
        editor.addAndMakeVisible(play);
        Amaranth::Properties::stylePropertyButton(play, "Play ping");
        play.setComponentID("ping");
        play.onClick = [this] { tail.audition = true; };
        setComponentID("tail");
        setWantsKeyboardFocus(true);
        view.setSelectedValue(tail.spectrum ? "spectrum" : "density");
        view.onChange = [this](const String& value) {
            tail.spectrum = value == "spectrum";
            repaint();
        };
        mode.onChange = [this](const String&) {
            auto next = shape();
            next.mode = (TailEnvelope::Mode) mode.selectedIndex();
            commit(next);
        };
        tail.visible = true;
    }

    ~TailEditor() override {
        endDrag();
        tail.visible = false;
    }

    void resized() override {
        view.setBounds(94, 10, 64, 24);
        tool.setBounds(166, 10, 84, 24);
        mode.setBounds(258, 10, 141, 24);
        play.setBounds(getRight() - 350, 10, 78, 24);
        mesh->setBounds(getLocalBounds());
    }

    void paint(Graphics& g) override {
        if (mesh->isVisible()) {
            return;
        }
        const auto current = shape();
        const auto axes = scale(current);
        const String modes[] { "log", "linear", "natural" };
        if (mode.selectedIndex() != (int) current.mode) {
            mode.setSelectedValue(modes[(int) current.mode]);
        }
        drawImpulse(g, tail, axes.area, duration(), effect.getSampleRate(), false);
        drawScales({ g, axes.area, axes.area }, current, axes);
        const auto label = axes.area.toNearestInt().reduced(8, 5).removeFromTop(18);
        g.setFont(FontOptions(12.f));
        g.setColour(Chrome::canvasBackground);
        g.drawText(readout(current), label.translated(0, 1), Justification::centredRight);
        g.setColour(Chrome::text);
        g.drawText(readout(current), label, Justification::centredRight);
        drawCurve(g, current, axes);
    }

    void mouseMove(const MouseEvent& e) override {
        const auto current = shape();
        hot = hit(current, scale(current), e.position);
        setMouseCursor(hot.index >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::CrosshairCursor);
        repaint();
    }

    void mouseExit(const MouseEvent&) override {
        hot = {};
        repaint();
    }

    void mouseDown(const MouseEvent& e) override {
        initial = shape();
        mapping = scale(initial);
        origin = e.position;
        hot = hit(initial, mapping, origin);
        if (e.mods.isPopupMenu()) {
            removeOrReset();
            return;
        }
        if (hot.index < 0 && !insertPoint()) {
            return;
        }
        active = hot;
        sharpness = initial.points[active.index].bend.sharpness;
        if (active.point()) {
            parameter = anchor(initial.points[active.index]);
            if (parameter) {
                parameter->beginChangeGesture();
            }
        }
        repaint();
    }

    void mouseDrag(const MouseEvent& e) override {
        if (active.index < 0) {
            return;
        }
        const auto delta = e.position - origin;
        auto next = initial;
        auto& p = next.points[active.index];
        const auto start = mapping.position(initial, p);
        if (active.point()) {
            p.db = mapping.level(next, start.y + delta.y);
            if (parameter) {
                parameter->setValueNotifyingHost(parameter->convertTo0to1(p.db));
                if (p.anchor != 1) {
                    repaint();
                    return;
                }
            }
            moveTime(next, delta.x);
        } else {
            const auto span = mapping.position(initial, initial.points[active.index + 1]) - start;
            p.bend = Curve::dragBend(p.bend, span.toDouble(), delta, sharpness);
        }
        tail.replace(std::move(next));
        repaint();
    }

    void mouseUp(const MouseEvent&) override { endDrag(); }

    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override {
        auto next = shape();
        const auto target = active.index >= 0 ? active : hit(next, scale(next), e.position);
        if (target.index >= (int) next.points.size() || target.segment != Curve::Hit::Grip
                || wheel.isInertial || e.mods.isShiftDown()
                || std::abs(wheel.deltaY) <= std::abs(wheel.deltaX)) {
            return;
        }
        auto& bend = next.points[target.index].bend;
        bend = Curve::scrollBend(bend, wheel.deltaY);
        sharpness = bend.sharpness;
        commit(next);
    }

private:
    RangedAudioParameter* anchor(const TailPoint& p) const {
        constexpr const char* ids[] { "early", "body", "tail" };
        return p.anchor < 0 ? nullptr : effect.state.getParameter(ids[p.anchor]);
    }

    TailEnvelope shape() const {
        auto result = tail.snapshot();
        for (auto& p : result.points) {
            if (auto* param = anchor(p)) {
                p.db = param->convertFrom0to1(param->getValue());
            }
        }
        return result;
    }

    Scale scale(const TailEnvelope& current) const {
        if (active.index >= 0) {
            return mapping;
        }
        float top = 0;
        for (auto& p : current.points) {
            top = jmax(top, p.db);
        }
        return { Plot::axes(getLocalBounds().toFloat(), 42), current.ordinate(-48),
                current.ordinate(6.f * std::ceil(roundToInt(top * 10) / 60.f)) };
    }

    float duration() const { return effect.state.getRawParameterValue("length")->load(); }

    String readout(const TailEnvelope& current) const {
        const Target target = active.index >= 0 ? active : hot;
        if (target.index < 0 || target.index >= (int) current.points.size()) {
            return "Tail gain (dB)";
        }
        const auto& p = current.points[target.index];
        if (!target.point()) {
            return "Sharpness   " + String(roundToInt(100 * p.bend.sharpness)) + "%";
        }
        return String(p.time * duration(), 3) + " s     " + String(p.db, 1) + " dB";
    }

    void drawScales(const Plot& graph, const TailEnvelope& current, const Scale& axes) const {
        const auto a = axes.area;
        for (int i = 0; i <= 4; ++i) {
            const float level = current.decibels(jmap(i * 0.25f, axes.low, axes.high));
            graph.label(String(roundToInt(level)), 19, a.getBottom() - i * a.getHeight() / 4);
        }
    }

    void drawCurve(Graphics& g, const TailEnvelope& current, const Scale& axes) const {
        const auto& points = current.points;
        Path line;
        line.startNewSubPath(axes.position(current, points.front()));
        for (size_t i = 1; i < points.size(); ++i) {
            Curve::append(line, axes.position(current, points[i]), points[i - 1].bend);
        }
        g.setColour(Colours::black.withAlpha(0.58f));
        g.strokePath(line, PathStrokeType(3.6f));
        g.setColour(Colour(0xffffdfa8));
        g.strokePath(line, PathStrokeType(1.6f));
        for (size_t i = 0; i < points.size(); ++i) {
            const auto p = axes.position(current, points[i]);
            const bool hover = hot.index == (int) i;
            const bool highlighted = hover && hot.point();
            Plot::intercept(g, p, highlighted ? Colours::white : Colour(0xffffaa64), highlighted ? 4.f : 3.f);
            if (i + 1 < points.size()) {
                const auto end = axes.position(current, points[i + 1]);
                if (end.x - p.x >= Curve::gripWidth && end.y != p.y) {
                    const auto grip = Curve::grip(p, end, points[i].bend);
                    Plot::intercept(g, grip, Chrome::text, hover && !hot.point() ? 4.f : 2.5f);
                }
            }
        }
    }

    Target hit(const TailEnvelope& current, const Scale& axes, Point<float> pos) const {
        const auto& points = current.points;
        for (int i = 0; i < (int) points.size(); ++i) {
            if (axes.position(current, points[i]).getDistanceFrom(pos) <= 8) {
                return { i };
            }
        }
        for (int i = 0; i + 1 < (int) points.size(); ++i) {
            const auto part = Curve::hitSegment(axes.position(current, points[i]),
                    axes.position(current, points[i + 1]), points[i].bend, pos);
            if (part != Curve::Hit::None) {
                return { i, part };
            }
        }
        return {};
    }

    bool insertPoint() {
        auto& points = initial.points;
        if (!mapping.area.contains(origin) || points.size() >= 128) {
            return false;
        }
        const double time = (origin.x - mapping.area.getX()) / mapping.area.getWidth();
        auto after = std::find_if(points.begin(), points.end(), [time](const auto& p) { return p.time > time; });
        const double gap = 8 / mapping.area.getWidth();
        if (after == points.end() || after == points.begin() || after->time - time < gap || time - (after - 1)->time < gap) {
            return false;
        }
        hot = { (int) (after - points.begin()) };
        points.insert(after, TailPoint { time, mapping.level(initial, origin.y) });
        tail.replace(initial);
        return true;
    }

    void moveTime(TailEnvelope& next, float dx) const {
        const int i = active.index;
        const double gap = 8 / mapping.area.getWidth();
        const double lo = next.points[i - 1].time + gap;
        const double hi = next.points[i + 1].time - gap;
        if (lo <= hi) {
            next.points[i].time = jlimit(lo, hi, next.points[i].time + dx / mapping.area.getWidth());
        }
    }

    void removeOrReset() {
        if (hot.index < 0) {
            return;
        }
        auto& point = initial.points[hot.index];
        if (!hot.point()) {
            point.bend = {};
        } else if (auto* param = anchor(point)) {
            param->beginChangeGesture();
            param->setValueNotifyingHost(param->getDefaultValue());
            param->endChangeGesture();
        } else {
            initial.points.erase(initial.points.begin() + hot.index);
        }
        hot = {};
        commit(initial);
    }

    void endDrag() {
        if (parameter) {
            parameter->endChangeGesture();
            parameter = nullptr;
        }
        if (active.index >= 0) {
            active = {};
            effect.updateHostDisplay(AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
            repaint();
        }
    }

    void commit(const TailEnvelope& next) {
        tail.replace(next);
        effect.updateHostDisplay(AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
        repaint();
    }

    Processor& effect;
    TailState& tail;
    std::unique_ptr<Component> mesh;
    TextButton play;
    PropertySegmentedSelector tool {{
        { "Gain", "gain", "gain", "Edit tail amplitude" },
        { "Mesh", "mesh", "mesh", "Edit the spectrum over time" }
    }};
    PropertySegmentedSelector view {{
        { "Density", "density", "density", "Stereo waveform density", {}, ReverbAssets::referenceCyclogram_svg },
        { "Spectrogram", "spectrum", "spectrum", "Spectrogram, 31 Hz to 20 kHz", {}, ReverbAssets::referenceSpectrogram_svg }
    }};
    PropertySegmentedSelector mode {{
        { "Log", "log", "log", "Interpolate in decibels" },
        { "Linear", "linear", "linear", "Interpolate in linear amplitude" },
        { "Natural", "natural", "natural", "Original Cycle decay with linear amplitude trim" }
    }};
    TailEnvelope initial;
    Scale mapping {};
    Point<float> origin;
    double sharpness {};
    Target active;
    Target hot;
    RangedAudioParameter* parameter {};
};

}

std::unique_ptr<Component> createTailEditor(Processor& effect, TailState& state, Component& editor) {
    return std::make_unique<TailEditor>(effect, state, editor);
}

}
