#include <Inter/CurveReshapeStrategy.h>
#include <Midi/CanvasChromePalette.h>
#include <UI/Properties/PropertyControls.h>

#include "TailEditor.h"

namespace Effects {

namespace {

namespace Chrome = Amaranth::CanvasChromePalette;
const Colour handle(0xffffaa64);

class TailMeshEditor final : public Component, public SettableTooltipClient {
public:
    TailMeshEditor(Processor& owner, TailState& state) :
            effect(owner)
        ,   tail(state) {
        setComponentID("tailMesh");
        setTooltip("Click the impulse to add or select a time slice. Drag its line to move it. Drag a frequency point for gain or scroll for sharpness. Right-click to remove a slice or reset a point.");
    }

    void paint(Graphics& g) override {
        const auto mesh = tail.meshSnapshot();
        selected = jmin(selected, (int) mesh.slices.size() - 1);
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
        graph.grid(36, 12, 4, 6);
        graph.label("+18", 19, area.getY());
        graph.label("0", 19, area.getCentreY());
        graph.label("-18", 19, area.getBottom());
        const String hz[] { "31", "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k" };
        if (cached != mesh.slices || cachedSlice != selected) {
            std::array<float, 561> db;
            mesh.response(slice.time, db.data(), (int) db.size());
            line.clear();
            line.startNewSubPath(area.getX(), y(db[0]));
            for (int i = 1; i < (int) db.size(); ++i) {
                line.lineTo(area.getX() + area.getWidth() * i / (db.size() - 1), y(db[i]));
            }
            cached = mesh.slices;
            cachedSlice = selected;
        }
        graph.trace(line, area.getCentreY());
        for (int i = 0; i < TailMesh::bands; ++i) {
            const float x = area.getX() + area.getWidth() * i / (TailMesh::bands - 1);
            graph.tick(hz[i], x);
            const bool active = band == i || scrollBand == i;
            Plot::intercept(g, { x, y(slice.db[i]) }, active ? Colours::white : handle, active ? 4.f : 3.f);
        }
        String level = "Gain (dB)";
        if (band >= 0) {
            level = Amaranth::Properties::formatPropertyFrequency(TailMesh::firstHz * (1 << band))
                    + "   " + String(slice.db[band], 1) + " dB";
        } else if (scrollBand >= 0) {
            level = "Sharpness  " + String(roundToInt(100 * slice.sharpness[scrollBand])) + "%";
        }
        g.setColour(Chrome::text);
        g.setFont(FontOptions(12.f));
        g.drawText(level + "   ·   " + String(slice.time * duration(), 3) + " s",
                area.toNearestInt().reduced(8, 3).removeFromTop(17), Justification::centredRight);
    }

    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override {
        if (wheel.isInertial || std::abs(wheel.deltaX) >= std::abs(wheel.deltaY)
                || !response().expanded(8).contains(e.position) || band >= 0 || moving) {
            return;
        }
        auto mesh = tail.meshSnapshot();
        selected = jmin(selected, (int) mesh.slices.size() - 1);
        scrollBand = frequencyBand(e.position.x);
        auto& sharpness = mesh.slices[selected].sharpness[scrollBand];
        sharpness = CurveReshapeStrategy::applySharpnessDelta(sharpness, wheel.deltaY * 0.4f);
        tail.replaceMesh(std::move(mesh));
        effect.updateHostDisplay(AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
        repaint();
    }

    void mouseMove(const MouseEvent&) override { clearReadout(); }
    void mouseExit(const MouseEvent&) override { clearReadout(); }

    void mouseDown(const MouseEvent& e) override {
        clearReadout();
        auto mesh = tail.meshSnapshot();
        selected = jmin(selected, (int) mesh.slices.size() - 1);
        const auto strip = timeline();
        const auto area = response();
        origin = e.position;
        if (strip.expanded(8).contains(origin)) {
            const float time = (origin.x - strip.getX()) / strip.getWidth();
            const auto previousSize = mesh.slices.size();
            const int index = mesh.selectOrInsert(time, 9.f / strip.getWidth(), !e.mods.isPopupMenu());
            if (index < 0) {
                return;
            }
            selected = index;
            if (e.mods.isPopupMenu()) {
                if (index > 0 && index + 1 < (int) mesh.slices.size()) {
                    mesh.slices.erase(mesh.slices.begin() + index);
                    --selected;
                    publish(mesh);
                }
            } else {
                if (mesh.slices.size() != previousSize) {
                    publish(mesh);
                }
                moving = index > 0 && index + 1 < (int) mesh.slices.size();
                start = mesh.slices[index].time;
            }
        } else if (area.expanded(8).contains(origin)) {
            band = frequencyBand(origin.x);
            auto& db = mesh.slices[selected].db[band];
            if (e.mods.isPopupMenu()) {
                db = 0;
                mesh.slices[selected].sharpness[band] = TailMesh::defaultSharpness;
                band = -1;
                publish(mesh);
            } else {
                if (std::abs(origin.y - y(db)) > 8) {
                    db = jlimit(-TailMesh::range, TailMesh::range,
                            (area.getCentreY() - origin.y) * 2 * TailMesh::range / area.getHeight());
                    publish(mesh);
                }
                start = db;
            }
        }
        repaint();
    }

    void mouseDrag(const MouseEvent& e) override {
        auto mesh = tail.meshSnapshot();
        if (selected >= (int) mesh.slices.size()) {
            return;
        }
        const auto delta = e.position - origin;
        if (moving && selected > 0 && selected + 1 < (int) mesh.slices.size()) {
            const float gap = 9.f / timeline().getWidth();
            const float low = mesh.slices[selected - 1].time + gap;
            const float high = mesh.slices[selected + 1].time - gap;
            if (low <= high) {
                mesh.slices[selected].time = jlimit(low, high, start + delta.x / timeline().getWidth());
                publish(mesh);
            }
        } else if (band >= 0) {
            mesh.slices[selected].db[band] = jlimit(-TailMesh::range, TailMesh::range,
                    start - delta.y * 2 * TailMesh::range / response().getHeight());
            publish(mesh);
        }
    }

    void mouseUp(const MouseEvent&) override {
        moving = false;
        band = -1;
        if (changed) {
            effect.updateHostDisplay(AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
            changed = false;
        }
        repaint();
    }

private:
    void clearReadout() {
        if (scrollBand >= 0) {
            scrollBand = -1;
            repaint();
        }
    }

    int frequencyBand(float x) const {
        const float position = (x - response().getX()) * (TailMesh::bands - 1) / response().getWidth();
        return jlimit(0, TailMesh::bands - 1, roundToInt(position));
    }

    Rectangle<float> axes() const { return Plot::axes(getLocalBounds().toFloat(), 42); }
    Rectangle<float> timeline() const { return axes().withHeight(84); }
    Rectangle<float> response() const { return axes().withTop(timeline().getBottom() + 22); }
    float y(float db) const {
        return response().getCentreY() - db * response().getHeight() / (2 * TailMesh::range);
    }
    float duration() const { return effect.state.getRawParameterValue("length")->load(); }

    void publish(const TailMesh& mesh) {
        tail.replaceMesh(mesh);
        changed = true;
        repaint();
    }

    Processor& effect;
    TailState& tail;
    int selected = 1;
    int band = -1;
    int scrollBand = -1;
    bool moving {};
    bool changed {};
    float start {};
    Point<float> origin;
    int cachedSlice = -1;
    std::vector<TailMesh::Slice> cached;
    Path line;
};

}

std::unique_ptr<Component> createTailMeshEditor(Processor& effect, TailState& state) {
    return std::make_unique<TailMeshEditor>(effect, state);
}

}
