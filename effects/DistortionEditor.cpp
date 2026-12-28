#include <Inter/CurveReshapeStrategy.h>
#include <Midi/CanvasChromePalette.h>
#include <UI/Properties/PropertyControls.h>

#include "DistortionModel.h"

namespace Effects {

namespace {

namespace Chrome = Amaranth::CanvasChromePalette;
using Amaranth::Properties::stylePropertyButton;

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

class DistortionEditor final : public Component, public FileDragAndDropTarget {
public:
    DistortionEditor(Processor& owner, DistortionState& state, Component& editor) :
            effect(owner)
        ,   curves(state) {
        setComponentID("contours");
        const auto button = [&](TextButton& control, String title, int x, int width, String id = {}) {
            editor.addAndMakeVisible(control);
            stylePropertyButton(control, title);
            control.setBounds(x, 10, width, 24);
            if (id.isNotEmpty()) {
                control.setClickingTogglesState(true);
                control.setColour(TextButton::buttonOnColourId, Colour(0xff30455b));
                control.setComponentID(id);
                attachments.add(new ButtonParameterAttachment(*effect.state.getParameter(id), control));
            }
        };
        button(shape, "Shaper 8x", 119, 77, "shape");
        button(body, "Impulse", 200, 67, "ir");
        button(order, "IR first", 271, 62, "first");
        button(level, "Auto gain", 337, 76, "auto");
        button(open, "Load IR...", 430, 76);
        button(reset, "Reset IR", 510, 73);
        open.onClick = [this] { chooseFile(); };
        reset.onClick = [this] {
            auto model = curves.snapshot();
            model.imported.reset();
            model.body = DistortionModel().body;
            commit(std::move(model));
        };
    }

    bool isInterestedInFileDrag(const StringArray& files) override { return files.size() == 1; }

    void filesDropped(const StringArray& files, int, int) override {
        if (!files.isEmpty()) {
            load(File(files[0]));
        }
    }

    void paint(Graphics& g) override {
        const auto model = curves.snapshot();
        updatePreview(model);
        drawCurve(g, model.shape, true, transfer);
        if (model.imported) {
            drawSample(g, model.imported->audio);
        }
        drawCurve(g, model.body, false, impulse);
        drawResponse(g);
    }

    void mouseMove(const MouseEvent& e) override {
        const bool left = isLeft(e.position);
        const auto axis = axes(left);
        const auto model = curves.snapshot();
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
        active = index;
        original = points[index];
        down = e.position;
        repaint();
    }

    void mouseDrag(const MouseEvent& e) override {
        auto model = curves.snapshot();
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
        active = -1;
        repaint();
    }

    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override {
        if (wheel.isInertial || std::abs(wheel.deltaY) <= std::abs(wheel.deltaX)) {
            return;
        }
        auto model = curves.snapshot();
        const bool left = isLeft(e.position);
        auto& points = left ? model.shape : model.body;
        const int index = axes(left).hit(points, e.position);
        if (index >= 0) {
            auto& s = points[index].sharpness;
            s = CurveReshapeStrategy::applySharpnessDelta(s, 0.4f * wheel.deltaY);
            commit(std::move(model));
        }
    }

private:
    float divider() const { return getWidth() * 0.44f; }
    bool isLeft(Point<float> p) const { return p.x < divider(); }

    Axes axes(bool left) const {
        const auto bounds = getLocalBounds().toFloat();
        const float split = divider();
        if (left) {
            return { Plot::axes(bounds.withWidth(split), 32), 0 };
        }
        return { Plot::axes(bounds.withTrimmedLeft(split), 32).withHeight(208), -1 };
    }

    Rectangle<float> spectrum() const {
        return axes(false).area.withBottom((float) getHeight() - 16).withTop(axes(false).area.getBottom() + 24);
    }

    void updatePreview(const DistortionModel& model) {
        const float cut = effect.state.getRawParameterValue("cut")->load();
        if (cachedShape != model.shape) {
            WaveshaperTransfer table;
            model.transfer(table);
            const auto a = axes(true);
            transfer.clear();
            transfer.startNewSubPath(a.point({ 0, 0 }));
            for (int i = 1; i <= 512; ++i) {
                const float x = i / 512.f;
                transfer.lineTo(a.point({ x, table.lookup(0.5f + 0.5f * x) }));
            }
            cachedShape = model.shape;
        }
        if (model.body == cachedBody && imported == model.imported && cut == cachedCut) {
            return;
        }
        cachedCut = cut;
        cachedBody = model.body;
        imported = model.imported;
        updateImpulse(model, cut);
    }

    void updateImpulse(const DistortionModel& model, float cut) {
        const auto b = axes(false);
        float samples[513];
        model.bodyPreview({ samples, 513 });
        impulse.clear();
        impulse.startNewSubPath(b.point({ 0, samples[0] }));
        for (int i = 1; i <= 512; ++i) {
            impulse.lineTo(b.point({ i / 512.f, samples[i] }));
        }
        Impulse ir;
        std::vector<float> decibels;
        model.impulse(ir, cut, &decibels);
        duration = 1000.f * model.length() / ir.rate;
        updateResponse(decibels, ir.rate);
    }

    void updateResponse(const std::vector<float>& decibels, double rate) {
        const auto s = spectrum();
        upperHz = jmin(20000.f, (float) rate / 2);
        response.clear();
        const float factor = std::pow(upperHz / 20, 1.f / 512);
        double hz = 20;
        for (int i = 0; i <= 512; ++i) {
            const int count = (int) decibels.size();
            const int bin = jlimit(0, count - 1, roundToInt(hz * 2 * count / rate) - 1);
            const float db = decibels[bin];
            const Point<float> point(s.getX() + i * s.getWidth() / 512, s.getY() - db * s.getHeight() / 48);
            if (i == 0) {
                response.startNewSubPath(point);
            } else {
                response.lineTo(point);
            }
            hz *= factor;
        }
    }

    void drawCurve(Graphics& g, const Contour& points, bool left, const Path& path) const {
        const auto axis = axes(left);
        const auto a = axis.area;
        Plot graph { g, a, getLocalBounds().toFloat() };
        graph.grid(left ? 36 : 48, left ? 32 : 20, left ? 9 : 12, left ? 8 : 5);
        if (left) {
            g.setColour(Chrome::mutedText.withAlpha(0.5f));
            g.drawLine(a.getX(), a.getBottom(), a.getRight(), a.getY());
        }
        graph.trace(path, left ? a.getBottom() : a.getCentreY());
        for (int i = 0; i <= 4; ++i) {
            const float unit = i * 0.25f;
            const float x = a.getX() + a.getWidth() * unit;
            graph.tick(left ? String(unit, 2) : String(unit * duration, 2) + " ms", x);
            const float y = a.getBottom() - a.getHeight() * unit - (i == 0 ? 3.f : 0.f);
            graph.label(String(jmap(unit, axis.minimum, 1.f), left ? 2 : 1), a.getX() - 17, y);
        }
        String text = left ? "Transfer" : imported ? "Impulse envelope" : "Impulse";
        for (int i = 0; i < (int) points.size(); ++i) {
            const bool hot = left == leftEdit && active == i;
            const auto& p = points[i];
            Plot::intercept(g, axis.point(p), hot ? Colours::white : Colour(0xffffaa64), hot ? 4 : 3);
            if (hot) {
                text = String(p.x, 3) + "   " + String(p.y, 3) + "   Sharpness " + String(roundToInt(p.sharpness * 100)) + "%";
            }
        }
        g.setFont(FontOptions(12.f));
        g.setColour(Chrome::text);
        g.drawText(text, a.toNearestInt().reduced(8, 5).removeFromTop(16),
                left ? Justification::centredLeft : Justification::centredRight);
    }

    void drawSample(Graphics& g, const AudioBuffer<float>& audio) const {
        const auto b = axes(false);
        const int width = (int) b.area.getWidth();
        g.setColour(Chrome::mutedText.withAlpha(0.6f));
        for (int x = 0; x < width; ++x) {
            const int start = x * audio.getNumSamples() / width;
            const int end = (x + 1) * audio.getNumSamples() / width;
            const auto range = audio.findMinMax(0, start, jmax(1, end - start));
            g.drawVerticalLine(roundToInt(x + b.area.getX()), b.point({ 0, range.getEnd() }).y,
                    b.point({ 0, range.getStart() }).y + 1);
        }
    }

    void drawResponse(Graphics& g) const {
        const auto s = spectrum();
        Plot graph { g, s, getLocalBounds().toFloat() };
        graph.grid(48, 12, 8, 3);
        for (int hz : { 20, 100, 500, 2000, 10000, 20000 }) {
            if (hz <= upperHz) {
                const float x = std::log(hz / 20.f) / std::log(upperHz / 20);
                graph.tick(hz >= 1000 ? String(hz / 1000) + "k" : String(hz), s.getX() + s.getWidth() * x);
            }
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
    TextButton shape;
    TextButton body;
    TextButton order;
    TextButton level;
    TextButton open;
    TextButton reset;
    OwnedArray<ButtonParameterAttachment> attachments;
    std::unique_ptr<FileChooser> chooser;
    bool leftEdit {};
    int active = -1;
    Point<float> down;
    Knot original {};
    Contour cachedShape;
    Contour cachedBody;
    std::shared_ptr<const Impulse> imported;
    float cachedCut = -1;
    float duration {};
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
