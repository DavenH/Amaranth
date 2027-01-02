#include <Inter/CurveReshapeStrategy.h>
#include <UI/Properties/PropertyControls.h>
#include <Automation/CurveSegment.h>

#include "Session.h"

namespace Effects {

namespace {

using namespace TailView;
using namespace Amaranth::Properties;
namespace Automation = Amaranth::ControlCurve;

String frequency(float phase) {
    return formatPropertyFrequency(TailMesh::firstHz * std::exp2(TailMesh::octaves * phase));
}

class Inspector final : public Component {
public:
    explicit Inspector(TailSession& owner) : session(owner), tail(owner.tail) {
        button(*this, prev, "prevVertex", [this] { select(-1); });
        button(*this, next, "nextVertex", [this] { select(1); });
        button(*this, pair, "pairNext", [this] {
            const ScopedLock guard(tail.lock);
            auto& m = tail.current().mesh;
            m.pair = m.paired(session.focus) ? -1 : session.focus;
            ++tail.revision;
            getParentComponent()->repaint();
        });
        pair.setTooltip("Move the next higher frequency with this vertex");
        const String names[] { "Time", "Frequency", "Gain", "Sharpness" };
        for (int i = 0; i < 4; ++i) {
            auto& row = *rows.add(new PropertySliderRow(*this, names[i]));
            row.label.setFont(Fonts::legend());
            row.value.setFont(Fonts::readout());
            row.unit.setFont(Fonts::legend());
            row.slider.setName(names[i]);
            row.slider.setRange(i == 2 ? -18. : 0., i == 2 ? 18. : 1., i == 2 ? 0.1 : 0.);
            row.slider.setColour(Slider::trackColourId, i == 0 ? mint : warm);
            row.slider.setColour(Slider::thumbColourId, i == 0 ? mint : warm);
            row.configureValuePresentation([this, i](double v) {
                if (i == 0) {
                    return String(v * session.duration(), 2) + " s";
                }
                if (i == 1) {
                    return frequency((float) v);
                }
                return i == 2 ? String(v, 1) + " dB" : String(roundToInt(v * 100)) + "%";
            }, [this, i](const String& text) -> std::optional<double> {
                if (i == 1) {
                    if (auto hz = parsePropertyFrequency(text, TailMesh::firstHz, 16000)) {
                        return std::log2(*hz / TailMesh::firstHz) / TailMesh::octaves;
                    }
                    return {};
                }
                if (auto n = parsePropertyNumber(text, i == 2 ? "dB" : i == 3 ? "%" : "s")) {
                    return *n / (i == 0 ? session.duration() : i == 3 ? 100. : 1.);
                }
                return {};
            }, i == 3 ? 0.45 : 0., i == 2 ? 0.5 : 0.01, i == 2 ? 0.1 : 0.001, names[i]);
            row.slider.onDragStart = [this, i] {
                dragging = true;
                if (i != 0) {
                    session.begin(TailSession::Edit::Mesh);
                }
            };
            row.slider.onDragEnd = [this] {
                dragging = false;
                session.finish();
            };
            row.slider.onValueChange = [this, i] { set(i, (float) rows[i]->slider.getValue()); };
        }
    }

    void refresh(const TailMesh& m) {
        const int i = session.focus;
        const auto point = m.at(i, session.cursor());
        const float values[] { point.time, point.phase, point.db, point.sharpness };
        for (int j = 0; j < 4; ++j) {
            auto& row = *rows[j];
            row.slider.setValue(values[j], dontSendNotification);
            if (!row.value.isBeingEdited()) {
                row.refreshValueText();
            }
        }
        rows[1]->slider.setEnabled(!m.fixed(i));
        rows[1]->value.setEnabled(!m.fixed(i));
        prev.setEnabled(i > 0);
        next.setEnabled(i + 1 < m.size());
        const bool paired = m.paired(i);
        pair.setToggleState(paired, dontSendNotification);
        pair.setEnabled(paired || (i > 0 && i + 2 < m.size()));
        pair.setButtonText(paired ? "Pair " + String(m.pair + 1) + String::fromUTF8("–") + String(m.pair + 2) : String("Pair next"));
    }

    void resized() override {
        prev.setBounds(91, 9, 24, 23);
        next.setBounds(118, 9, 24, 23);
        pair.setBounds(getWidth() - 103, 9, 90, 23);
        for (int i = 0; i < 4; ++i) {
            rows[i]->setBounds({ 7, 46 + i * 38, getWidth() - 14, 30 }, 65, 2, 61);
            rows[i]->label.setJustificationType(Justification::centredLeft);
            rows[i]->label.setColour(Label::textColourId, i == 0 ? mint : ink);
        }
    }

    void paint(Graphics& g) override {
        panel(g, getLocalBounds().toFloat(), Colour(0xff1d262f));
        Plot::intercept(g, { 17, 21 }, warm, 7);
        g.setColour(ink);
        g.setFont(Fonts::value());
        g.drawText("Vertex " + String(session.focus + 1), 28, 6, 65, 29, Justification::centredLeft);
        g.setColour(Colour(0xff34404c));
        for (int y : { 41, 80 }) {
            g.drawHorizontalLine(y, 13, getWidth() - 13.f);
        }
    }

private:
    void select(int delta) {
        session.focus += delta;
        getParentComponent()->repaint();
    }

    void set(int row, float value) {
        const ScopedLock guard(tail.lock);
        if (row == 0) {
            session.time = value;
        } else {
            auto& m = tail.current().mesh;
            const int i = session.focus;
            if (!isPositiveAndBelow(i, m.size())) {
                return;
            }
            if (!dragging) {
                session.begin(TailSession::Edit::Mesh);
            }
            const int k = m.pin(i, session.time);
            if (k >= 0) {
                auto& p = m.rails[i][k];
                if (row == 1) {
                    m.move(i, k, session.time, value);
                } else if (row == 2) {
                    p.db = value;
                } else {
                    p.sharpness = value;
                }
                tail.changed();
            }
            if (!dragging) {
                session.finish();
            }
        }
        getParentComponent()->repaint();
    }

    TailSession& session;
    TailState& tail;
    bool dragging {};
    OwnedArray<PropertySliderRow> rows;
    ToolButton prev { String::fromUTF8("‹") };
    ToolButton next { String::fromUTF8("›") };
    ToolButton pair { "Pair next" };
};

class TailMeshEditor final : public Component {
public:
    explicit TailMeshEditor(TailSession& owner) :
            session(owner)
        ,   tail(owner.tail)
        ,   inspector(owner)
        ,   focus(session.focus)
        ,   time(session.time) {
        setComponentID("tailMesh");
        addAndMakeVisible(inspector);
        button(*this, add, "timePoint", [this] {
            const ScopedLock guard(tail.lock);
            auto& m = model();
            session.begin(TailSession::Edit::Mesh);
            if (m.key(focus, time) >= 0) {
                m.unpin(focus, time);
            } else {
                m.pin(focus, time);
            }
            tail.changed();
            session.finish();
            repaint();
        });
    }

    void resized() override {
        inspector.setBounds(getWidth() - 292, 54, 292, 204);
        add.setBounds(450, 13, 148, 28);
    }

    void paint(Graphics& g) override {
        const ScopedLock guard(tail.lock);
        const auto& m = model();
        const int k = m.key(focus, time);
        add.setButtonText(k <= 0 || k + 1 == (int) m.rails[focus].size()
                ? "+   Add time point" : "Remove time point");
        add.setEnabled(k < 0 ? m.rails[focus].size() < TailMesh::maxKeys
                             : k > 0 && k + 1 < (int) m.rails[focus].size());
        inspector.refresh(m);
        panel(g, { 0, 54, inspector.getX() - 10.f, 204 });
        panel(g, getLocalBounds().toFloat().withTrimmedTop(268));
        drawRails(g, m);
        drawResponse(g, m);
    }

    void mouseDown(const MouseEvent& e) override {
        const ScopedLock guard(tail.lock);
        auto& m = model();
        origin = e.position;
        action = Idle;
        generation = tail.recall;
        if (timeline().expanded(10, 17).contains(origin)) {
            startRail(m, e);
        } else if (response().expanded(9).contains(origin)) {
            startCurve(m, e);
        }
        repaint();
    }

    void mouseDrag(const MouseEvent& e) override {
        const ScopedLock guard(tail.lock);
        if (action == Idle || generation != tail.recall) {
            return;
        }
        auto& m = model();
        const auto delta = (e.position - origin) * (e.mods.isShiftDown() ? 0.1f : 1.f);
        if (action == Scrub) {
            time = jlimit(0.f, 1.f, start.time + delta.x / timeline().getWidth());
            repaint();
            return;
        }
        if (action == Bend) {
            auto candidate = m.rails[focus][index].bend;
            if (!gesture.move(candidate, e.position - origin, e.mods.isShiftDown())) {
                return;
            }
            m.bend(focus, index, candidate);
        } else {
            if (index < 0) {
                index = m.pin(focus, time);
                if (index < 0) {
                    return;
                }
            }
            auto& point = m.rails[focus][index];
            if (action == Rail) {
                time = m.move(focus, index, start.time + delta.x / timeline().getWidth(),
                        start.phase - delta.y / timeline().getHeight());
            } else if (action == Move) {
                m.move(focus, index, time, start.phase + delta.x / response().getWidth());
                point.db = jlimit(-18.f, 18.f, start.db - delta.y * 36 / response().getHeight());
            } else {
                const float h = response().getHeight();
                const float change = CurveReshapeStrategy::sharpnessDelta(-origin.y / h, -origin.y / h,
                        -(origin.y + delta.y) / h, -position(start).y / h, 1.f, 1.f, scale);
                point.sharpness = CurveReshapeStrategy::applySharpnessDelta(start.sharpness, change);
            }
        }
        tail.changed();
        repaint();
    }

    void mouseUp(const MouseEvent&) override {
        action = Idle;
        session.finish();
        repaint();
    }

    void mouseMove(const MouseEvent& e) override {
        const ScopedLock guard(tail.lock);
        const bool over = hitRail(model(), e.position).band >= 0 || nearest(model(), e.position).second <= 9;
        setMouseCursor(over ? MouseCursor::DraggingHandCursor : MouseCursor::CrosshairCursor);
    }

    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override {
        if ((action != Idle && action != Bend) || !Automation::sharpnessWheel(e, wheel)) {
            return;
        }
        const ScopedLock guard(tail.lock);
        auto& m = model();
        if (action == Bend) {
            if (generation == tail.recall) {
                m.bend(focus, index, gesture.scroll(m.rails[focus][index].bend, wheel.deltaY));
                tail.changed();
                repaint();
            }
            return;
        }
        const auto hit = hitRail(m, e.position);
        const auto [band, distance] = nearest(m, e.position);
        if (hit.grip) {
            session.begin(TailSession::Edit::Mesh);
            m.bend(hit.band, hit.key, Automation::scrollBend(m.rails[hit.band][hit.key].bend, wheel.deltaY));
        } else if (distance <= 9) {
            session.begin(TailSession::Edit::Mesh);
            focus = band;
            const int k = m.pin(band, time);
            if (k >= 0) {
                auto& p = m.rails[band][k];
                p.sharpness = CurveReshapeStrategy::applySharpnessDelta(p.sharpness, wheel.deltaY * 0.4f);
            }
        } else {
            return;
        }
        tail.changed();
        session.finish();
        repaint();
    }

private:
    enum Action { Idle, Scrub, Move, Reshape, Bend, Rail };
    struct Hit {
        int band = -1;
        int key = -1;
        bool grip {};
    };

    TailMesh& model() {
        auto& m = tail.current().mesh;
        focus = jlimit(0, m.size() - 1, focus);
        return m;
    }

    Rectangle<float> timeline() const { return { 51, 72, inspector.getX() - 83.f, 158 }; }
    Rectangle<float> response() const { return { 51, 287, getWidth() - 77.f, getHeight() - 315.f }; }
    float y(float db) const { return response().getCentreY() - db * response().getHeight() / 36; }

    Point<float> position(const TailMesh::Pole& p) const {
        return { response().getX() + response().getWidth() * p.phase, y(p.db) };
    }

    Point<float> railPoint(const TailMesh::Pole& p) const {
        return { timeline().getX() + p.time * timeline().getWidth(),
                timeline().getBottom() - p.phase * timeline().getHeight() };
    }

    Hit hitRail(const TailMesh& m, Point<float> pos) const {
        Hit hit;
        float best = 10;
        for (int i = 0; i < m.size(); ++i) {
            const auto& r = m.rails[i];
            for (int j = 0; j < (int) r.size(); ++j) {
                const auto a = railPoint(r[j]);
                const float d = a.getDistanceFrom(pos);
                if (d < best) {
                    hit = { i, j };
                    best = d;
                }
                if (i == focus && j + 1 < (int) r.size()
                        && Automation::hitSegment(a, railPoint(r[j + 1]), r[j].bend, pos) == Automation::Hit::Grip) {
                    return { i, j, true };
                }
            }
        }
        if (hit.band < 0 && timeline().contains(pos)) {
            const float t = (pos.x - timeline().getX()) / timeline().getWidth();
            for (int i = 0; i < m.size(); ++i) {
                const float distance = std::abs(pos.y - railPoint(m.at(i, t)).y);
                if (distance < best) {
                    hit = { i };
                    best = distance;
                }
            }
        }
        return hit;
    }

    void startRail(TailMesh& m, const MouseEvent& e) {
        const auto hit = hitRail(m, origin);
        const auto area = timeline();
        const float cursor = jlimit(0.f, 1.f, (origin.x - area.getX()) / area.getWidth());
        if (hit.band < 0 || origin.y < area.getY() - 4) {
            action = Scrub;
            time = cursor;
            start.time = time;
            return;
        }
        focus = hit.band;
        index = hit.key;
        session.begin(TailSession::Edit::Mesh);
        if (hit.grip) {
            start = m.rails[focus][index];
            const auto span = railPoint(m.rails[focus][index + 1]) - railPoint(start);
            if (Automation::resetGrip(e)) {
                m.bend(focus, index, {});
                tail.changed();
            } else {
                gesture = { start.bend, span.toDouble() };
                action = Bend;
            }
            return;
        }
        time = index < 0 ? cursor : m.rails[focus][index].time;
        if (e.mods.isPopupMenu()) {
            m.unpin(focus, time);
            tail.changed();
            return;
        }
        if (e.getNumberOfClicks() > 1) {
            index = m.pin(focus, time);
            tail.changed();
        } else {
            // A paired neighbour may not have a key at this time yet.
            index = -1;
        }
        start = m.at(focus, time);
        action = Rail;
    }

    std::pair<int, float> nearest(const TailMesh& m, Point<float> pos) const {
        int band = 0;
        float distance = std::numeric_limits<float>::max();
        for (int i = 0; i < m.size(); ++i) {
            const float d = position(m.at(i, time)).getDistanceFrom(pos);
            if (d < distance) {
                band = i;
                distance = d;
            }
        }
        return { band, distance };
    }

    void startCurve(TailMesh& m, const MouseEvent& e) {
        const auto [band, distance] = nearest(m, origin);
        session.begin(TailSession::Edit::Mesh);
        if (e.mods.isPopupMenu()) {
            if (distance <= 9 && m.removePoint(band)) {
                focus = jmin(band, m.size() - 1);
                tail.changed();
            }
            return;
        }
        updatePath(m, time);
        Point<float> closest;
        line.getNearestPoint(origin, closest);
        index = -1;
        if (e.mods.isAltDown() || (distance > 9 && closest.getDistanceFrom(origin) <= 6)) {
            focus = band;
            action = Reshape;
            scale = scales[focus];
        } else {
            if (distance > 9) {
                const auto area = response();
                const int added = m.insertPoint(time, (origin.x - area.getX()) / area.getWidth(),
                        jlimit(-18.f, 18.f, (area.getCentreY() - origin.y) * 36 / area.getHeight()));
                if (added < 0) {
                    return;
                }
                focus = added;
                tail.changed();
            } else {
                focus = band;
            }
            action = Move;
        }
        start = m.at(focus, time);
    }

    Path railPath(const TailMesh::Rail& rail) const {
        Path path;
        path.startNewSubPath(railPoint(rail.front()));
        for (size_t i = 1; i < rail.size(); ++i) {
            Automation::append(path, railPoint(rail[i]), rail[i - 1].bend);
        }
        return path;
    }

    void drawRails(Graphics& g, const TailMesh& m) {
        const auto a = timeline();
        const Plot plot { g, a, a };
        const float t = session.cursor();
        const float x = a.getX() + t * a.getWidth();
        const auto& image = session.spectrum[1] ? tail.preview.spectrum : tail.map;
        g.setOpacity(1);
        g.drawImage(image, a, RectanglePlacement::stretchToFit);
        plot.grid(40, 9, 5, 1);
        timeGrid(plot, session.duration(), x);
        for (int i : { 0, 1, 3, 5, 7, 9 }) {
            plot.label(labels[i], 31, a.getBottom() - i * a.getHeight() / 9);
        }
        if (!tail.linked) {
            for (auto& rail : tail.channels[1 - tail.side()].mesh.rails) {
                ghost(g, railPath(rail));
            }
        }
        g.setColour(mint);
        g.drawVerticalLine(roundToInt(x), a.getY() - 10, a.getBottom());
        Path mark;
        mark.addTriangle(x - 5, a.getY() - 13, x + 5, a.getY() - 13, x, a.getY() - 4);
        g.fillPath(mark);
        for (int i = 0; i < m.size(); ++i) {
            const auto& rail = m.rails[i];
            const auto path = railPath(rail);
            const auto colour = i == focus ? warm : m.paired(i) ? Colour(0xffefc398) : grey;
            g.setColour(Colours::black.withAlpha(0.45f));
            g.strokePath(path, PathStrokeType(i == focus ? 4.f : 2.5f));
            g.setColour(colour.withAlpha(i == focus ? 1.f : m.paired(i) ? 0.8f : 0.5f));
            g.strokePath(path, PathStrokeType(i == focus ? 2.f : 1.2f));
            for (auto& p : rail) {
                Plot::intercept(g, railPoint(p), colour, i == focus ? 9 : 6);
            }
            const auto pos = railPoint(m.at(i, t));
            Plot::intercept(g, pos, i == focus ? warm : mint, i == focus ? 8 : 5);
            if (i == focus) {
                ring(g, pos);
                drawGrips(g, rail);
            }
        }
        tag(g, String(t * session.duration(), 2) + " s", { x, a.getBottom() + 14 }, mint);
    }

    void drawGrips(Graphics& g, const TailMesh::Rail& rail) const {
        for (size_t i = 1; i < rail.size(); ++i) {
            const auto startPoint = railPoint(rail[i - 1]);
            const auto end = railPoint(rail[i]);
            if (Automation::hasGrip(startPoint, end)) {
                const auto grip = Automation::grip(startPoint, end, rail[i - 1].bend);
                Automation::paintGrip(g, grip, ink, Colour(0xff17202b), action == Bend && index == (int) i - 1);
            }
        }
    }

    static void ring(Graphics& g, Point<float> p) {
        g.setColour(warm);
        g.drawEllipse(Rectangle<float>(14, 14).withCentre(p), 1.2f);
    }

    Path responsePath(const TailMesh& m, float t, std::vector<float>& curveScales) const {
        const auto area = response();
        const int width = roundToInt(area.getWidth());
        std::vector<float> db(width + 1);
        m.response(t, db.data(), width + 1, curveScales);
        Path path;
        path.startNewSubPath(area.getX(), y(db[0]));
        for (int i = 1; i <= width; ++i) {
            path.lineTo(area.getX() + i, y(db[i]));
        }
        return path;
    }

    void updatePath(const TailMesh& m, float t) {
        if (cached == tail.revision && atTime == t) {
            return;
        }
        line = responsePath(m, t, scales);
        if (!tail.linked) {
            std::vector<float> unused;
            other = responsePath(tail.channels[1 - tail.side()].mesh, t, unused);
        }
        cached = tail.revision;
        atTime = t;
    }

    void drawResponse(Graphics& g, const TailMesh& m) {
        const auto a = response();
        const Plot plot { g, a, a };
        plot.grid(72, 24, 8, 4);
        const float t = session.cursor();
        const auto pole = m.at(focus, t);
        const auto pos = position(pole);
        for (int i = 0; i <= 9; ++i) {
            const float x = a.getX() + a.getWidth() * i / 9;
            if (std::abs(x - pos.x) > 45) {
                plot.label(labels[i], x, a.getBottom() + 14);
            }
        }
        for (int db = -18; db <= 18; db += 6) {
            plot.label((db > 0 ? "+" : "") + String(db), 30, y((float) db));
        }
        plot.label("dB", 30, a.getY() - 11);
        updatePath(m, t);
        auto fill = line;
        fill.lineTo(a.getRight(), a.getCentreY());
        fill.lineTo(a.getX(), a.getCentreY());
        fill.closeSubPath();
        ColourGradient gradient(Colour(0xa6ffb073), 0, a.getY(), Colour(0x93518bcc), 0, a.getBottom(), false);
        gradient.addColour(0.49, Colour(0x37ffb073));
        gradient.addColour(0.51, Colour(0x2676b2ef));
        g.setGradientFill(gradient);
        g.fillPath(fill);
        if (!tail.linked) {
            ghost(g, other);
            plot.label(tail.side() ? "- -  Left" : "- -  Right", a.getRight() - 50, a.getY() + 13);
        }
        g.setColour(warm.withAlpha(0.4f));
        const float dashes[] { 3, 4 };
        g.drawDashedLine({ pos.x, a.getY(), pos.x, a.getBottom() }, dashes, 2);
        g.setColour(Colour(0xffe9ddc9));
        g.strokePath(line, PathStrokeType(1.9f));
        for (int i = 0; i < m.size(); ++i) {
            Plot::intercept(g, position(m.at(i, t)), i == focus || m.paired(i) ? warm : ink, i == focus ? 9 : 7);
        }
        ring(g, pos);
        tag(g, frequency(pole.phase), { jmin(pos.x, a.getRight() - 14), a.getBottom() + 14 }, warm);
        g.setColour(mint);
        g.setFont(Fonts::readout());
        g.drawText("EQ at " + String(t * session.duration(), 2) + " s", a.toNearestInt().reduced(10, 6),
                Justification::topLeft);
    }

    TailSession& session;
    TailState& tail;
    Inspector inspector;
    int& focus;
    float& time;
    ToolButton add;
    const StringArray labels { "31", "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k" };
    int cached = -1;
    int generation {};
    float atTime {};
    Path line, other;
    std::vector<float> scales;
    Automation::BendGesture gesture;
    Action action = Idle;
    int index = -1;
    Point<float> origin;
    TailMesh::Pole start {};
    float scale {};
};

}

std::unique_ptr<Component> createTailMeshEditor(TailSession& session) {
    return std::make_unique<TailMeshEditor>(session);
}

}
