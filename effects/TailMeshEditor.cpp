#include <Inter/CurveReshapeStrategy.h>
#include <Midi/CanvasChromePalette.h>
#include <UI/Properties/PropertyControls.h>

#include "EditorFonts.h"
#include "TailEditor.h"

namespace Effects {

namespace {

namespace Chrome = Amaranth::CanvasChromePalette;
using namespace Amaranth::Properties;
const Colour handle(0xffffaa64);

class TailMeshEditor final : public Component {
public:
    TailMeshEditor(Processor& owner, TailState& state, Component& editor) :
            effect(owner)
        ,   tail(state) {
        setComponentID("tailMesh");
        editor.addChildComponent(sharpness);
        editor.addChildComponent(label);
        sharpness.setName("Sharpness");
        sharpness.setSliderStyle(Slider::RotaryVerticalDrag);
        sharpness.setMouseCursor(MouseCursor::UpDownResizeCursor);
        sharpness.setRelativeDragDistance(dialDragPixels);
        sharpness.setDoubleClickReturnValue(true, TailMesh::defaultSharpness);
        stylePropertyLabel(label, "Sharpness");
        label.setFont(Fonts::readout());
        label.setBounds(300, 10, 102, 24);
        label.setJustificationType(Justification::centredLeft);
        sharpness.setBounds(261, 4, 36, 36);
        sharpness.onValueChange = [this] {
            auto mesh = snapshot();
            mesh.slices[selected].points[focus].sharpness = (float) sharpness.getValue();
            publish(mesh);
            if (!sharpness.isMouseButtonDown()) {
                finish();
            }
        };
        sharpness.onDragEnd = [this] { finish(); };
    }

    void visibilityChanged() override {
        label.setVisible(isVisible());
        sharpness.setVisible(isVisible());
        if (isVisible()) {
            syncSharpness(snapshot());
        }
    }

    void paint(Graphics& g) override {
        const auto mesh = snapshot();
        const auto& slice = mesh.slices[selected];
        const auto strip = timeline();
        drawImpulse(g, tail, strip, duration(), effect.getSampleRate(), true);
        for (int i = 0; i < (int) mesh.slices.size(); ++i) {
            const float x = strip.getX() + strip.getWidth() * mesh.slices[i].time;
            const auto colour = i == selected ? handle : Chrome::text.withAlpha(0.65f);
            g.setColour(colour);
            g.drawVerticalLine(roundToInt(x), strip.getY(), strip.getBottom());
            Plot::intercept(g, { x, strip.getY() }, colour, i == selected ? 4.f : 3.f);
        }

        const auto area = response();
        Plot graph { g, area, getLocalBounds().toFloat() };
        graph.grid(72, 24, 8, 6);
        graph.label("+18", 19, area.getY());
        graph.label("0", 19, area.getCentreY());
        graph.label("-18", 19, area.getBottom());
        const String hz[] { "31", "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k" };
        for (int i = 0; i <= TailMesh::octaves; ++i) {
            graph.tick(hz[i], area.getX() + area.getWidth() * i / TailMesh::octaves);
        }
        updatePath(mesh);
        graph.trace(line, area.getCentreY());
        for (int i = 0; i < (int) slice.points.size(); ++i) {
            const bool active = focus == i;
            Plot::intercept(g, position(slice.points[i]), active ? Colours::white : handle, active ? 4.f : 3.f);
        }
        const auto& point = slice.points[focus];
        const auto frequency = TailMesh::firstHz * std::exp2(TailMesh::octaves * point.phase);
        const String level = formatPropertyFrequency(frequency) + "   " + String(point.db, 1) + " dB";
        g.setColour(Chrome::text);
        g.setFont(Fonts::readout());
        g.drawText(level + "   ·   " + String(slice.time * duration(), 3) + " s",
                area.toNearestInt().reduced(8, 3).removeFromTop(17), Justification::centredRight);
        syncSharpness(mesh);
    }

    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override {
        if (wheel.isInertial || std::abs(wheel.deltaX) >= std::abs(wheel.deltaY)
                || !response().expanded(8).contains(e.position) || action != Idle) {
            return;
        }
        auto mesh = snapshot();
        auto& slice = mesh.slices[selected];
        focus = nearest(slice, e.position);
        auto& value = slice.points[focus].sharpness;
        value = CurveReshapeStrategy::applySharpnessDelta(value, wheel.deltaY * 0.4f);
        publish(mesh);
        finish();
    }

    void mouseMove(const MouseEvent& e) override {
        const auto mesh = snapshot();
        const auto& slice = mesh.slices[selected];
        const auto p = position(slice.points[nearest(slice, e.position)]);
        setMouseCursor(e.position.getDistanceFrom(p) <= 9 ? MouseCursor::DraggingHandCursor
                : onCurve(e.position) ? MouseCursor::UpDownResizeCursor : MouseCursor::CrosshairCursor);
    }

    void mouseDown(const MouseEvent& e) override {
        auto mesh = snapshot();
        origin = e.position;
        if (timeline().expanded(8).contains(origin)) {
            selectTime(mesh, e.mods.isPopupMenu());
        } else if (response().expanded(8).contains(origin)) {
            selectPole(mesh, e.mods);
        }
        syncSharpness(mesh);
        repaint();
    }

    void mouseDrag(const MouseEvent& e) override {
        if (action == Idle) {
            return;
        }
        auto mesh = snapshot();
        auto& slice = mesh.slices[selected];
        const auto delta = e.position - origin;
        if (action == TimeDrag && selected > 0 && selected + 1 < (int) mesh.slices.size()) {
            const float low = mesh.slices[selected - 1].time + 0.01f;
            const float high = mesh.slices[selected + 1].time - 0.01f;
            if (low <= high) {
                slice.time = jlimit(low, high, startTime + delta.x / timeline().getWidth());
            }
        } else if (action == Move) {
            auto& point = slice.points[focus];
            point.db = jlimit(-TailMesh::range, TailMesh::range,
                    start.db - delta.y * 2 * TailMesh::range / response().getHeight());
            if (focus > 0 && focus + 1 < (int) slice.points.size()) {
                const float low = slice.points[focus - 1].phase + 0.001f;
                const float high = slice.points[focus + 1].phase - 0.001f;
                if (low <= high) {
                    point.phase = jlimit(low, high, start.phase + delta.x / response().getWidth());
                }
            }
        } else if (action == Reshape) {
            const float height = response().getHeight();
            const float change = CurveReshapeStrategy::sharpnessDelta(-origin.y / height, -origin.y / height,
                    -e.position.y / height, -position(start).y / height, 1.f, 1.f, scale);
            slice.points[focus].sharpness = CurveReshapeStrategy::applySharpnessDelta(start.sharpness, change);
        }
        publish(mesh);
    }

    void mouseUp(const MouseEvent&) override { finish(); }

private:
    void selectTime(TailMesh& mesh, bool remove) {
        const float time = (origin.x - timeline().getX()) / timeline().getWidth();
        const auto previousSize = mesh.slices.size();
        const int index = mesh.selectOrInsert(time, 0.01f, !remove);
        if (index < 0) {
            return;
        }
        selected = index;
        if (index > 0 && index + 1 < (int) mesh.slices.size()) {
            if (remove) {
                mesh.slices.erase(mesh.slices.begin() + index);
                --selected;
            } else {
                action = TimeDrag;
                startTime = mesh.slices[index].time;
            }
        }
        if (mesh.slices.size() != previousSize) {
            publish(mesh);
        }
    }

    void selectPole(TailMesh& mesh, ModifierKeys mods) {
        auto& slice = mesh.slices[selected];
        const int index = nearest(slice, origin);
        const bool hit = origin.getDistanceFrom(position(slice.points[index])) <= 9;
        if (mods.isPopupMenu()) {
            if (hit) {
                if (!mesh.removePoint(index)) {
                    slice.points[index] = { slice.points[index].phase };
                }
                focus = jmin(index, (int) slice.points.size() - 1);
                publish(mesh);
            }
            return;
        }
        updatePath(mesh);
        if (mods.isAltDown() || (!hit && onCurve(origin))) {
            action = Reshape;
            focus = index;
            scale = scales[index];
        } else if (hit) {
            action = Move;
            focus = index;
        } else {
            const auto area = response();
            const float db = (area.getCentreY() - origin.y) * 2 * TailMesh::range / area.getHeight();
            const int added = mesh.insertPoint(selected, (origin.x - area.getX()) / area.getWidth(),
                    jlimit(-TailMesh::range, TailMesh::range, db));
            if (added < 0) {
                return;
            }
            focus = added;
            action = Move;
            publish(mesh);
        }
        start = slice.points[focus];
    }

    void updatePath(const TailMesh& mesh) {
        if (cached == mesh.slices && cachedSlice == selected) {
            return;
        }
        const auto area = response();
        const int width = roundToInt(area.getWidth());
        std::vector<float> db(width + 1);
        mesh.response(mesh.slices[selected].time, db.data(), width + 1, scales);
        line.clear();
        line.startNewSubPath(area.getX(), y(db[0]));
        for (int i = 1; i <= width; ++i) {
            line.lineTo(area.getX() + i, y(db[i]));
        }
        cached = mesh.slices;
        cachedSlice = selected;
    }

    bool onCurve(Point<float> p) const {
        Point<float> closest;
        line.getNearestPoint(p, closest);
        return closest.getDistanceFrom(p) <= 6;
    }

    int nearest(const TailMesh::Slice& slice, Point<float> p) const {
        auto distance = [&](auto& point) { return p.getDistanceSquaredFrom(position(point)); };
        const auto& points = slice.points;
        return (int) (std::min_element(points.begin(), points.end(), [&](auto& a, auto& b) {
            return distance(a) < distance(b);
        }) - points.begin());
    }

    Rectangle<float> axes() const { return Plot::axes(getLocalBounds().toFloat(), 42); }
    Rectangle<float> timeline() const { return axes().withHeight(126); }
    Rectangle<float> response() const { return axes().withTop(timeline().getBottom() + 22); }
    float y(float db) const {
        return response().getCentreY() - db * response().getHeight() / (2 * TailMesh::range);
    }
    Point<float> position(const TailMesh::Pole& point) const {
        return { response().getX() + response().getWidth() * point.phase, y(point.db) };
    }
    float duration() const { return effect.state.getRawParameterValue("length")->load(); }

    TailMesh snapshot() {
        auto mesh = tail.meshSnapshot();
        selected = jmin(selected, (int) mesh.slices.size() - 1);
        focus = jmin(focus, (int) mesh.slices[selected].points.size() - 1);
        return mesh;
    }

    void syncSharpness(const TailMesh& mesh) {
        const float value = mesh.slices[selected].points[focus].sharpness;
        sharpness.setValue(value, dontSendNotification);
        label.setText("Sharpness  " + String(roundToInt(100 * value)) + "%", dontSendNotification);
    }

    void publish(const TailMesh& mesh) {
        syncSharpness(mesh);
        tail.replaceMesh(mesh);
        changed = true;
        repaint();
    }

    void finish() {
        action = Idle;
        if (changed) {
            effect.modelChanged();
            changed = false;
        }
        repaint();
    }

    Processor& effect;
    TailState& tail;
    Label label;
    PrecisionSlider sharpness;
    enum { Idle, TimeDrag, Move, Reshape } action = Idle;
    int selected = 1;
    int focus = 4;
    bool changed {};
    float startTime {};
    float scale {};
    TailMesh::Pole start {};
    Point<float> origin;
    int cachedSlice = -1;
    std::vector<TailMesh::Slice> cached;
    std::vector<float> scales;
    Path line;
};

}

std::unique_ptr<Component> createTailMeshEditor(Processor& effect, TailState& state, Component& editor) {
    return std::make_unique<TailMeshEditor>(effect, state, editor);
}

}
