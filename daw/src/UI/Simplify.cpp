#include "UI/Workspace.h"
#include "Project/AutomationFit.h"
#include "Midi/ControlCurve.h"

namespace Daw {

using namespace juce;
namespace {

using AutomationFit::Points;

struct Target {
    Tree clip;
    var events;
    std::shared_ptr<const Points> source;
};

class SimplifyPanel final : public Component {
public:
    using Commit = std::function<void(const Target&, const Points&)>;

    SimplifyPanel(std::vector<Target> lanes, Commit commit, const Theme& theme) :
            palette(theme)
        ,   targets(std::move(lanes)) {
        setSize(358, 220);
        for (const auto& target : targets) {
            const auto clip = target.clip;
            String name = isParameterLane(laneOf(clip))
                    ? clipLabel(clip)
                    : controllerName(laneOf(clip));
            if (clip.hasProperty("patternId")) {
                name += " (linked)";
            }
            PopupMenu::Item item(name);
            item.itemID = lane.getNumItems() + 1;
            if (targets.size() > 1) {
                item.shortcutKeyDescription = "Bar " + String(1. + (double) clip["startBeat"] / 4., 2);
            }
            lane.getRootMenu()->addItem(std::move(item));
        }
        lane.setSelectedItemIndex(0, dontSendNotification);
        lane.setBounds(146, 8, 202, 25);
        lane.setVisible(targets.size() > 1);
        addChildComponent(lane);
        lane.onChange = [this] { update(); };
        setupControls();
        cancel.onClick = [this] { close(); };
        apply.onClick = [this, commit] {
            if (apply.isEnabled()) {
                commit(current(), fit);
                close();
            }
        };
        update();
    }

    void paint(Graphics& g) override {
        g.fillAll(palette.surface);
        g.setFont(Theme::boldFont(15.f));
        g.setColour(palette.text);
        g.drawText("Simplify automation", 12, 8, 136, 25, Justification::centredLeft);
        g.setFont(FontOptions(13.f));
        g.setColour(palette.navigationAccent);
        if (!lane.isVisible()) {
            g.drawText(lane.getText(), 150, 8, 196, 25, Justification::centredRight);
        }
        g.drawText("Max error", 12, 150, 76, 26, Justification::centredLeft);
        g.drawText(slider.getTextFromValue(slider.getValue()), 294, 150, 52, 26, Justification::centredRight);
        g.setColour(palette.insetBackground);
        g.fillRoundedRectangle(10.f, 40.f, 338.f, 102.f, 5.f);
        drawCurve(g, *current().source, palette.periwinkle.withAlpha(0.6f), false);
        if (!fit.empty()) {
            drawCurve(g, fit, palette.copper, true);
        }
    }

private:
    const Target& current() const { return targets[(size_t) lane.getSelectedItemIndex()]; }

    void close() {
        if (auto* box = findParentComponentOfClass<CallOutBox>()) {
            box->dismiss();
        }
    }

    void setupControls() {
        for (Component* child : std::initializer_list<Component*> { &slider, &apply, &cancel }) {
            addAndMakeVisible(child);
        }
        slider.setName("Maximum error");
        slider.textFromValueFunction = [](double value) {
            return String(100. * value / 127., 1) + "%";
        };
        slider.setRange(1., 8., 1.);
        slider.setValue(2., dontSendNotification);
        slider.setTextBoxStyle(Slider::NoTextBox, true, 0, 0);
        slider.setColour(Slider::trackColourId, palette.copper);
        slider.setColour(Slider::thumbColourId, palette.text);
        slider.setBounds(82, 150, 210, 26);
        slider.onValueChange = [this] { update(); };
        apply.setBounds(268, 180, 80, 28);
        apply.setColour(TextButton::buttonColourId, palette.areaSelection);
        cancel.setBounds(182, 180, 80, 28);
    }

    void drawCurve(Graphics& g, const Points& points, Colour colour, bool handles) const {
        const auto& source = *current().source;
        const double start = source.front().beat;
        const double span = source.back().beat - start;
        Path path;
        g.setColour(colour);
        for (size_t i = 0; i < points.size(); ++i) {
            const auto& point = points[i];
            Point<float> p { 18.f + (float) ((point.beat - start) / span * 322.), 134.f - point.value * 86.f / 127.f };
            if (i == 0) {
                path.startNewSubPath(p);
            } else {
                Amaranth::ControlCurve::append(path, p, points[i - 1].bend);
            }
            const float radius = handles ? 2.6f : 1.7f;
            g.fillEllipse(p.x - radius, p.y - radius, 2 * radius, 2 * radius);
        }
        g.strokePath(path, PathStrokeType(handles ? 1.7f : 1.f));
    }

    void update() {
        worker.removeAllJobs(true, 0);
        apply.setEnabled(false);
        fit.clear();
        repaint();
        worker.addJob([panel = SafePointer<SimplifyPanel>(this), id = ++generation, source = current().source,
                limit = slider.getValue()] {
            const auto* job = ThreadPoolJob::getCurrentThreadPoolJob();
            auto result = AutomationFit::simplify(*source, limit, [job] { return job->shouldExit(); });
            if (!job->shouldExit()) {
                MessageManager::callAsync([panel, id, result = std::move(result)]() mutable {
                    if (panel && id == panel->generation) {
                        panel->publish(std::move(result));
                    }
                });
            }
        });
    }

    void publish(Points result) {
        fit = std::move(result);
        apply.setEnabled(fit.size() < current().source->size());
        repaint();
    }

    const Theme palette;
    std::vector<Target> targets;
    Points fit;
    int generation = 0;
    ComboBox lane;
    Slider slider;
    TextButton cancel { "Cancel" }, apply { "Apply" };
    ThreadPool worker { 1 };
};

}

void Workspace::simplifyAutomation() {
    if (!roll || !recorder.preview().empty()) {
        return;
    }
    const auto& selection = roll->controlSelection();
    std::vector<std::set<int>> indices(automation.size());
    for (size_t i = 0; i < owners.size(); ++i) {
        if (selection.empty() || selection.count((int) i)) {
            const auto [source, index] = owners[i];
            indices[source].insert(index);
        }
    }
    std::vector<Target> targets;
    for (size_t i = 0; i < automation.size(); ++i) {
        if (indices[i].size() >= 3) {
            const auto& lane = automation[i];
            auto points = AutomationFit::window(lane.events, indices[i]);
            if (points.front().beat < points.back().beat) {
                targets.push_back({ lane.clip, lane.events, std::make_shared<const Points>(std::move(points)) });
            }
        }
    }
    if (targets.empty()) {
        notice("Choose at least three automation points in one clip");
        return;
    }
    auto commit = [owner = SafePointer<Workspace>(this), revision = session.revision()](const Target& target, const Points& fit) {
        if (!owner) {
            return;
        }
        if (owner->session.revision() != revision) {
            owner->notice("Project changed. Reopen Simplify to update the preview.");
            return;
        }
        owner->send(object({ { "type", "setCCLane" }, { "clipId", target.clip["id"] }, { "keepSelection", true },
                { "cc", AutomationFit::replace(target.events, *target.source, fit) } }));
    };
    auto panel = std::make_unique<SimplifyPanel>(std::move(targets), std::move(commit), palette);
    auto& box = CallOutBox::launchAsynchronously(std::move(panel), simplify.getBounds(), this);
    box.setDismissalMouseClicksAreAlwaysConsumed(true);
}

}
