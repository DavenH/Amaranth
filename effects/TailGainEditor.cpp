#include "GainEditor.h"
#include "TailSession.h"

namespace Effects {

namespace {

using namespace TailView;
using Amaranth::Properties::PropertySegmentedSelector;

class TailGainEditor final : public GainEditor {
public:
    explicit TailGainEditor(TailSession& owner) :
            GainEditor(owner.effect)
        ,   session(owner)
        ,   tail(session.tail) {
        setComponentID("tailGain");
        for (auto* item : { &mode, &zoom }) {
            Fonts::styleSelector(*item);
            addAndMakeVisible(*item);
        }
        mode.onChange = [this](const String&) {
            session.begin(TailSession::Edit::Envelope);
            {
                const ScopedLock guard(tail.lock);
                tail.current().curve.mode = (TailEnvelope::Mode) mode.selectedIndex();
                tail.changed();
            }
            session.finish();
            repaint();
        };
        zoom.setSelectedValue("full");
        zoom.onChange = [this](const String&) { repaint(); };
    }

    ~TailGainEditor() override {
        endTiming();
        endDrag();
    }

    void resized() override {
        mode.setBounds(509, 13, 123, 28);
        zoom.setBounds(684, 13, 136, 28);
    }

    void paint(Graphics& g) override {
        const auto current = shape();
        if (mode.selectedIndex() != (int) current.mode) {
            mode.setSelectedValue(current.mode == TailEnvelope::Mode::Log ? "log" : "linear");
        }
        g.setFont(Fonts::readout());
        g.setColour(grey);
        g.drawText("Decay", 456, 12, 45, 30, Justification::centred);
        g.drawText("View", 632, 12, 50, 30, Justification::centred);
        panel(g, getLocalBounds().toFloat().withTrimmedTop(54));
        const auto axes = scale(current);
        const auto a = visibleArea();
        const Plot plot { g, a, a };
        drawBackground(g, axes.area, a);
        plot.grid(40, 27, 5, 3);
        timeGrid(plot, session.duration() * a.getWidth() / axes.area.getWidth());
        plot.label("dB", 29, a.getY() - 11);
        float previous = -100;
        for (int db = roundToInt(current.decibels(axes.high)); db >= -48; db -= 6) {
            const float y = axes.position(current, { 0, (float) db }).y;
            if (db == -48 || (y - previous >= 20 && a.getBottom() - y >= 20)) {
                plot.label(String(db), 29, y);
                previous = y;
            }
        }
        {
            Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(a.expanded(7).toNearestInt());
            if (!tail.linked) {
                drawOther(g, axes, current);
            }
            drawCurve(g, current, axes);
            if (tail.playhead >= 0) {
                const float x = axes.area.getX() + axes.area.getWidth() * session.cursor();
                g.setColour(mint);
                g.drawVerticalLine(roundToInt(x), a.getY(), a.getBottom());
            }
        }
        drawLabels(g, axes, current);
    }

    void mouseDown(const MouseEvent& e) override {
        if (!visibleArea().expanded(9).contains(e.position)) {
            return;
        }
        session.begin(TailSession::Edit::Envelope);
        const auto current = shape();
        const auto axes = scale(current);
        const auto target = hit(current, axes, e.position);
        if (target.point() && target.index <= 1) {
            clock = effect.state.getParameter(TailTiming::parameter(3 + target.index, tail.side()));
            clock->beginChangeGesture();
            if (e.mods.isPopupMenu()) {
                clock->setValueNotifyingHost(clock->getDefaultValue());
                endTiming();
                session.finish();
                return;
            }
            initialMs = clock->convertFrom0to1(clock->getValue());
            frozenWidth = axes.area.getWidth();
            foot = target.index == 0;
            if (foot) {
                return;
            }
        }
        GainEditor::mouseDown(e);
    }

    void mouseDrag(const MouseEvent& e) override {
        if (clock) {
            const float dx = e.getDistanceFromDragStartX() * (e.mods.isShiftDown() ? 0.1f : 1.f);
            const float ms = initialMs + dx * 1000 * session.duration() / frozenWidth;
            clock->setValueNotifyingHost(clock->convertTo0to1(ms));
            repaint();
        }
        if (!foot) {
            GainEditor::mouseDrag(e);
        }
    }

    void mouseUp(const MouseEvent& e) override {
        endTiming();
        GainEditor::mouseUp(e);
        session.finish();
    }

    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override {
        session.begin(TailSession::Edit::Envelope);
        GainEditor::mouseWheelMove(e, wheel);
        session.finish();
    }

private:
    void endTiming() {
        if (clock) {
            clock->endChangeGesture();
            clock = nullptr;
        }
        foot = false;
        frozenWidth = 0;
    }

    void drawBackground(Graphics& g, Rectangle<float> area, Rectangle<float> clip) const {
        Image image;
        {
            const ScopedLock guard(tail.lock);
            image = session.spectrum[0] ? tail.preview.spectrum : tail.preview.density;
        }
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(clip.toNearestInt());
        g.setOpacity(0.85f);
        g.drawImage(image, area, RectanglePlacement::stretchToFit);
    }

    void drawOther(Graphics& g, const Scale& axes, const TailEnvelope& current) const {
        const auto other = envelope(1 - tail.side());
        Path path;
        path.startNewSubPath(axes.position(current, other.points.front()));
        for (size_t i = 1; i < other.points.size(); ++i) {
            Curve::append(path, axes.position(current, other.points[i]), other.points[i - 1].bend);
        }
        ghost(g, path);
    }

    void drawLabels(Graphics& g, const Scale& axes, const TailEnvelope& current) const {
        const auto a = visibleArea();
        const auto& points = current.points;
        for (auto& p : points) {
            const auto pos = axes.position(current, p);
            if (pos.x > a.getRight() || p.anchor < 0) {
                continue;
            }
            const bool onset = p.anchor == 3 || p.anchor == 0;
            const String names[] { "Attack", "Body", "Tail", "Pre-delay" };
            const double sec = p.anchor == 0 ? p.time - points[0].time : p.time;
            const String value = onset ? String(roundToInt(sec * session.duration() * 1000)) + " ms"
                                       : String(p.db, 1) + " dB";
            const float x = jlimit(a.getX() + 60, a.getRight() - 60, pos.x + (p.anchor == 3 ? 90 : 0));
            tag(g, names[p.anchor] + "   " + value,
                    { x, pos.y + (pos.y < a.getY() + 32 ? 24 : -23) }, onset ? mint : ink);
        }
    }

    RangedAudioParameter* anchor(const TailPoint& p) const override {
        return p.anchor < 0 || p.anchor > 2 ? nullptr
                : effect.state.getParameter(TailTiming::parameter(p.anchor, tail.side()));
    }

    TailEnvelope envelope(int side) const {
        const auto timing = TailTiming::read(effect, side);
        const ScopedLock guard(tail.lock);
        return timing.resolved(tail.channels[side], session.duration());
    }

    TailEnvelope shape() const override { return envelope(tail.side()); }
    void replace(TailEnvelope next) override {
        const ScopedLock guard(tail.lock);
        TailTiming::store(tail.current(), std::move(next));
        tail.changed();
    }

    Rectangle<float> visibleArea() const {
        return getLocalBounds().toFloat().withTrimmedTop(76).withTrimmedBottom(28)
                .withTrimmedLeft(51).withTrimmedRight(26);
    }

    Rectangle<float> plotArea() const override {
        auto a = visibleArea();
        if (frozenWidth > 0) {
            return a.withWidth(frozenWidth);
        }
        if (zoom.selectedIndex() == 1) {
            const auto timing = TailTiming::read(effect, tail.side());
            const float seconds = jmax(0.25f, (timing.attack + timing.delay) * 0.0015f);
            a.setWidth(a.getWidth() * jmax(1.f, session.duration() / seconds));
        }
        return a;
    }

    String gainTitle() const override { return "Tail gain (dB)"; }
    String timeLabel(double t) const override { return String(t * session.duration(), 3) + " s"; }
    float minimumTop() const override { return 6; }
    float pointSize() const override { return 8; }
    bool canInsertAfter(const TailPoint& p) const override { return p.anchor != 3; }

    TailSession& session;
    TailState& tail;
    RangedAudioParameter* clock {};
    float initialMs {};
    float frozenWidth {};
    bool foot {};
    PropertySegmentedSelector mode {{
        { "Log", "log", "log" }, { "Linear", "linear", "linear" }
    }};
    PropertySegmentedSelector zoom {{
        { "Full tail", "full", "full" }, { "Attack", "attack", "zoomAttack" }
    }};
};

}

std::unique_ptr<Component> createTailGainEditor(TailSession& session) {
    return std::make_unique<TailGainEditor>(session);
}

}
