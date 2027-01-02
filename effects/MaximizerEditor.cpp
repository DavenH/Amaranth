#include <Automation/CurveSegment.h>
#include <Midi/CanvasChromePalette.h>
#include <UI/CompressorTransfer.h>
#include <UI/Properties/PropertyControls.h>

#include "EditorFonts.h"
#include "MaximizerBand.h"

namespace Effects {
namespace {

using Band = MaximizerBand;
using Transfer = Amaranth::CompressorTransfer;
namespace Curve = Amaranth::ControlCurve;
namespace Chrome = Amaranth::CanvasChromePalette;

struct Geometry {
    explicit Geometry(Rectangle<float> cell, const Band& band) :
            area(cell.reduced(4).withTrimmedRight(5))
        ,   sharpnessLabel(area.reduced(6, 4).removeFromBottom(19).removeFromRight(82))
        ,   transfer(area, band.value(Band::Threshold), band.value(Band::Ratio),
                    band.value(Band::Makeup), band.value(Band::Width), band.bend()) {
        // Expand only when makeup would move a handle off the graph.
        auto& b = transfer.bounds;
        const float low = jmin(-60.f, -60.f + transfer.makeup);
        const float high = jmax(0.f, transfer.makeup - transfer.curve.reduction(0));
        const float scale = b.getHeight() / (high - low);
        b = b.withY(b.getY() + high * scale).withHeight(60 * scale);
        if (transfer.responseAt(input(sharpnessLabel.getX())).y > sharpnessLabel.getY() - 6) {
            sharpnessLabel.setY(area.getY() + 4);
        }
    }

    Point<float> grip() const {
        const auto& curve = transfer.curve;
        const auto corner = transfer.point(curve.threshold(), curve.threshold() + transfer.makeup);
        const auto p = Curve::grip(corner, transfer.end(), curve.bend());
        return transfer.responseAt(input(p.x));
    }

    float input(float x) const {
        const auto& b = transfer.bounds;
        return (x - b.getRight()) * 60 / b.getWidth();
    }

    bool hasGrip() const {
        return transfer.curve.ratio() > 1 && transfer.end().x - transfer.knee().x >= Curve::gripWidth;
    }

    Band::Parameter hit(Point<float> p) const {
        if (p.getDistanceFrom(transfer.knee()) <= 9) {
            return Band::Threshold;
        }
        if (p.getDistanceFrom(transfer.end()) <= 10) {
            return Band::Ratio;
        }
        if (hasGrip() && p.getDistanceFrom(grip()) <= 9) {
            return Band::BendX;
        }
        const float x = jlimit(transfer.bounds.getX(), transfer.bounds.getRight(), p.x);
        if (std::abs(transfer.responseAt(input(x)).y - p.y) <= 9) {
            if (x < transfer.knee().x) {
                return Band::Makeup;
            }
            return hasGrip() ? Band::BendX : Band::Ratio;
        }
        return Band::Count;
    }

    Rectangle<float> area;
    Rectangle<float> sharpnessLabel;
    Transfer transfer;
};

class BandEditor final : public Component {
public:
    explicit BandEditor(Band& model) : band(model) {
        setComponentID(band.name.toLowerCase() + "Transfer");
        for (auto* parameter : band.parameters) {
            attachments.add(new ParameterAttachment(*parameter, [this](float) {
                geometryCache.reset();
                repaint();
            }));
        }
    }

    ~BandEditor() override { finish(); }

    void resized() override { geometryCache.reset(); }

    void paint(Graphics& g) override {
        const auto& geometry = current();
        const auto cell = getLocalBounds().toFloat();
        const auto& curve = geometry.transfer;
        const auto area = geometry.area;
        const Plot plot { g, area, cell };
        const auto target = active == Band::Count ? hot : active;
        plot.grid(20, 20, 4, 4);
        {
            Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(area.expanded(4).toNearestInt());
            g.setColour(Colour(0xff566272));
            g.drawLine({ curve.point(-60, -60), curve.point(0, 0) });
            if (target == Band::Threshold) {
                const auto centre = curve.knee().x;
                const float width = curve.bounds.getWidth() * curve.curve.width() / 60;
                g.setColour(plot.accent(0.6f).withAlpha(0.09f));
                g.fillRect(centre - width / 2, area.getY(), width, area.getHeight());
            }
            plot.trace(curve.response(), area.getBottom(), getX());
            const auto mark = [&](Point<float> p, Band::Parameter parameter, Colour colour) {
                const bool highlight = parameter == target;
                Plot::intercept(g, p, highlight ? Colours::white : colour, highlight ? 4.f : 3.f);
            };
            const auto accent = Colour(0xffffaa64);
            mark(curve.responseAt(-60), Band::Makeup, accent);
            mark(curve.end(), Band::Ratio, accent);
            if (geometry.hasGrip()) {
                Curve::paintGrip(g, geometry.grip(), Chrome::text, Chrome::canvasBackground, target == Band::BendX);
            }
            mark(curve.knee(), Band::Threshold, accent);
        }

        g.setFont(Fonts::section());
        g.setColour(Chrome::text);
        g.drawText(band.name, cell.reduced(10, 8), Justification::topLeft);
        const float reduction = band.reduction.load() * 0.1f;
        g.setColour(plot.accent(0.9f));
        g.setFont(Fonts::control());
        g.drawText(String(0.f - reduction, 1) + " dB", cell.reduced(10, 8).withTrimmedTop(20),
                Justification::topLeft);
        g.fillRect(area.withX(area.getRight() + 3).withWidth(4).withHeight(area.getHeight() * jmin(1.f, reduction / 30)));
        if (target == Band::BendX) {
            g.setFont(Fonts::legend());
            g.setColour(Chrome::text);
            const auto text = "Sharpness " + String(roundToInt(100 * band.value(Band::Sharpness))) + "%";
            g.drawText(text, geometry.sharpnessLabel, Justification::centredRight);
        }
    }

    void mouseMove(const MouseEvent& e) override {
        setHot(current().hit(e.position));
    }

    void mouseExit(const MouseEvent&) override { setHot(Band::Count); }

    void mouseDown(const MouseEvent& e) override {
        finish();
        initial = current();
        const auto target = initial->hit(e.position);
        setHot(target);
        if (target == Band::Count) {
            return;
        }
        if (e.mods.isPopupMenu() || (target == Band::BendX && Curve::resetGrip(e))) {
            reset(target);
            return;
        }
        active = target;
        origin = e.position;
        fine = e.mods.isShiftDown();
        attachments[active]->beginGesture();
        if (active == Band::BendX) {
            const auto& graph = initial->transfer;
            const auto& curve = graph.curve;
            const auto span = graph.end() - graph.point(curve.threshold(), curve.threshold() + graph.makeup);
            gesture = { curve.bend(), span.toDouble() };
            attachments[Band::BendY]->beginGesture();
        }
        repaint();
    }

    void mouseDrag(const MouseEvent& e) override {
        if (active == Band::Count) {
            return;
        }
        const auto delta = (e.position - origin) * (fine ? 0.1f : 1.f);
        const auto& graph = initial->transfer;
        const auto& curve = graph.curve;
        const float dx = 60 * delta.x / graph.bounds.getWidth();
        const float dy = -60 * delta.y / graph.bounds.getHeight();
        switch (active) {
            case Band::Threshold: set(active, curve.threshold() + dx); break;
            case Band::Makeup: set(active, graph.makeup + dy); break;
            case Band::Ratio: {
                const float span = jmax(6.f, -curve.threshold());
                const float slope = jlimit(0.05f, 1.f, 1 / curve.ratio() + dy / span);
                set(active, 1 / slope);
                break;
            }
            case Band::BendX: {
                auto next = band.bend();
                if (!gesture.move(next, e.position - origin, fine)) {
                    break;
                }
                set(Band::BendX, (float) next.elbow.x);
                set(Band::BendY, (float) next.elbow.y);
                break;
            }
            default: break;
        }
    }

    void mouseUp(const MouseEvent& e) override {
        finish();
        setHot(current().hit(e.position));
        repaint();
    }

    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override {
        if (wheel.isInertial || std::abs(wheel.deltaX) >= std::abs(wheel.deltaY)) {
            return;
        }
        const auto target = active == Band::Count ? current().hit(e.position) : active;
        if (target == Band::BendX) {
            if (!Curve::sharpnessWheel(e, wheel)) {
                return;
            }
            const auto next = gesture.scroll(band.bend(), wheel.deltaY);
            attachments[Band::Sharpness]->setValueAsCompleteGesture((float) next.sharpness);
        } else if (active == Band::Count && target == Band::Threshold) {
            attachments[Band::Width]->setValueAsCompleteGesture(band.value(Band::Width) + wheel.deltaY * 12.f);
        }
    }

private:
    const Geometry& current() {
        if (!geometryCache) {
            geometryCache.emplace(getLocalBounds().toFloat(), band);
        }
        return *geometryCache;
    }

    void setHot(Band::Parameter next) {
        if (hot == next) {
            return;
        }
        hot = next;
        if (hot == Band::Threshold) {
            setMouseCursor(MouseCursor::LeftRightResizeCursor);
        } else if (hot == Band::Ratio || hot == Band::Makeup) {
            setMouseCursor(MouseCursor::UpDownResizeCursor);
        } else {
            setMouseCursor(hot == Band::Count ? MouseCursor::NormalCursor : MouseCursor::DraggingHandCursor);
        }
        repaint();
    }

    void set(Band::Parameter parameter, float value) {
        attachments[parameter]->setValueAsPartOfGesture(value);
    }

    void reset(Band::Parameter parameter) {
        const auto restore = [&](Band::Parameter p) {
            RangedAudioParameter* param = band.parameters[p];
            attachments[p]->setValueAsCompleteGesture(param->convertFrom0to1(param->getDefaultValue()));
        };
        restore(parameter);
        if (parameter == Band::BendX) {
            restore(Band::BendY);
            restore(Band::Sharpness);
        }
    }

    void finish() {
        if (active != Band::Count) {
            attachments[active]->endGesture();
            if (active == Band::BendX) {
                attachments[Band::BendY]->endGesture();
            }
            active = Band::Count;
        }
    }

    Band& band;
    OwnedArray<ParameterAttachment> attachments;
    Band::Parameter hot = Band::Count;
    Band::Parameter active = Band::Count;
    std::optional<Geometry> geometryCache;
    std::optional<Geometry> initial;
    Point<float> origin;
    Curve::BendGesture gesture;
    bool fine {};
};

class TransferEditor final : public DialOverlay {
public:
    TransferEditor(Band (&models)[3], int height) : plotHeight(height) {
        setInterceptsMouseClicks(false, true);
        for (auto& band : models) {
            addAndMakeVisible(bands.add(new BandEditor(band)));
        }
    }

    void resized() override {
        const int stride = (getWidth() + 16) / bands.size();
        for (int i = 0; i < bands.size(); ++i) {
            bands[i]->setBounds(i * stride, 0, stride - 16, plotHeight);
        }
    }

    Placement placeDial(int slot, Rectangle<int> row) const override {
        if (slot < 9) {
            const int band = slot / 3;
            const auto area = bands[band]->getBounds();
            const int width = area.getWidth() / 3;
            return { row.withX(area.getX() + slot % 3 * width).withWidth(width), tints[band] };
        }
        return { globalDial(slot - 9, row.translated(0, globalInset)), Chrome::navigationAccent };
    }

    void paint(Graphics& g) override {
        using Amaranth::Properties::PropertyControlMetrics::dialCaptionHeight;
        const auto lastRow = getLocalBounds().removeFromBottom(dialHeight);
        const auto bandRow = lastRow.translated(0, -dialRowStride);
        for (int i = 0; i < bands.size(); ++i) {
            // Both bottom corners share their centres with the outer knobs.
            const auto dial = placeDial(i * 3, bandRow).bounds.withTrimmedTop(dialCaptionHeight).toFloat();
            const float radius = dial.getWidth() * 0.5f;
            const auto box = bands[i]->getBounds().toFloat().withBottom(dial.getCentreY() + radius);
            Path tint;
            tint.addRoundedRectangle(box.getX(), box.getY(), box.getWidth(), box.getHeight(),
                    radius, radius, false, false, true, true);
            g.setColour(tints[i].withAlpha(0.055f));
            g.fillPath(tint);
        }
        const auto row = lastRow.translated(0, globalInset);
        g.setFont(Fonts::section());
        g.setColour(Chrome::text);
        g.drawText("Global", row.withWidth(titleWidth), Justification::centred);
        g.setColour(Chrome::border);
        for (int index = 1; index < (int) std::size(globalGroups); ++index) {
            if (globalGroups[index] != globalGroups[index - 1]) {
                const int x = (globalDial(index - 1, row).getRight() + globalDial(index, row).getX()) / 2;
                g.drawVerticalLine(x, row.getY() + 12.f, row.getBottom() - 6.f);
            }
        }
    }

private:
    static Rectangle<int> globalDial(int index, Rectangle<int> row) {
        constexpr int width = 76;
        const int space = row.getWidth() - titleWidth - (int) std::size(globalGroups) * width;
        return row.withX(titleWidth + index * width + globalGroups[index] * space / 3).withWidth(width);
    }

    static constexpr int globalInset = 4;
    static constexpr int titleWidth = 76;
    static constexpr int globalGroups[] { 0, 1, 1, 2, 2, 3 };
    const Colour tints[3] { Colour(0xffffab74), Colour(0xff8ecac2), Chrome::focus };
    const int plotHeight;
    OwnedArray<BandEditor> bands;
};

}

std::unique_ptr<Component> createMaximizerEditor(MaximizerBand (&bands)[3], int plotHeight) {
    return std::make_unique<TransferEditor>(bands, plotHeight);
}

}
