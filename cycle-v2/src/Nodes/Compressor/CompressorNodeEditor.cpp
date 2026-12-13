#include "Graph/NodeParameterMap.h"
#include "Nodes/Compressor/CompressorNodeEditor.h"
#include "Nodes/Compressor/CompressorPreviewPainter.h"
#include "UI/Editors/NodePropertyControlBinding.h"
#include "UI/ExpandedEditorChrome.h"

namespace CycleV2 {

namespace {

constexpr int kPreviewHeight = 202;
constexpr int kPropertyStart = 270;

class CompressorEditorComponent final : public Component {
public:
    CompressorEditorComponent(
            NodeEditorCommands& commandsToUse,
            NodeEditorPresentation& presentationToUse) :
            commands     (commandsToUse)
        ,   presentation (presentationToUse)
        ,   chrome       (*this, "COMPRESSOR", "compressorEditor",
                    [this] { presentation.closeNodeEditor(); },
                    [this](bool enabled) {
                        commands.setNodeParameterValue(
                                node.id, "enabled", "Enabled", enabled ? 1.f : 0.f);
                    })
        ,   threshold        (*this, commands, "threshold", "Threshold")
        ,   ratio            (*this, commands, "ratio", "Ratio")
        ,   attack           (*this, commands, "attack", "Attack")
        ,   release          (*this, commands, "release", "Release")
        ,   makeup           (*this, commands, "makeup", "Makeup") {
        addAndMakeVisible(dynamicsGroup);
        addAndMakeVisible(timingGroup);
        configureControls();
    }

    void setNode(const Node& nextNode) {
        node = nextNode;
        const NodeParameterMap parameters(node);
        chrome.setEnabled(parameters.boolValue("enabled", true));
        threshold.bind(node.id, parameters.floatValue("threshold", -18.f));
        ratio.bind(node.id, parameters.floatValue("ratio", 4.f));
        attack.bind(node.id, parameters.floatValue("attack", 10.f));
        release.bind(node.id, parameters.floatValue("release", 150.f));
        makeup.bind(node.id, parameters.floatValue("makeup", 0.f));
        repaint();
    }

    void paint(Graphics& graphics) override {
        chrome.paint(graphics);
        if (node.id.isNotEmpty()) {
            paintCompressorTransfer(graphics, previewBounds(), node);
        }
    }

    void resized() override {
        chrome.resized();
        Rectangle<int> rows(18, kPropertyStart, getWidth() - 36, getHeight() - kPropertyStart);
        dynamicsGroup.setBounds(rows.removeFromTop(PropertyControlMetrics::groupLabelHeight));
        layoutCompactRow(threshold, rows);
        layoutCompactRow(ratio, rows);
        timingGroup.setBounds(
                rows.removeFromTop(PropertyControlMetrics::groupLabelHeight));
        layoutCompactRow(attack, rows);
        layoutCompactRow(release, rows);
        makeup.setBounds(rows.removeFromTop(PropertyControlMetrics::compactRowHeight));
    }

    var automationState() const {
        auto* state = new DynamicObject();
        state->setProperty("kind", "COMPRESSOR");
        state->setProperty("enabled", chrome.isEnabled());
        state->setProperty("dynamicsGroup", propertyGroupLabelAutomationState(dynamicsGroup));
        state->setProperty(
                "timingGroup",
                propertyGroupLabelAutomationState(timingGroup));
        Array<var> controls;
        for (const auto* row : propertyRows()) {
            var value = propertySliderRowAutomationState(*row);
            value.getDynamicObject()->setProperty("id", row->parameterId());
            value.getDynamicObject()->setProperty("value", row->slider.getValue());
            value.getDynamicObject()->setProperty("readout", row->valueText());
            controls.add(value);
        }
        state->setProperty("controls", controls);
        return state;
    }

private:
    void configureControls() {
        configureRows();
        configure(threshold, -60.0, 0.0, -18.0, "dB", 0.1, 0.01);
        configure(ratio, 1.0, 20.0, 4.0, ":1", 0.1, 0.01);
        configure(attack, 0.1, 100.0, 10.0, "ms", 1.0, 0.1);
        configure(release, 10.0, 1000.0, 150.0, "ms", 10.0, 1.0);
        configure(makeup, 0.0, 24.0, 0.0, "dB", 0.1, 0.01);
        attack.slider.setSkewFactorFromMidPoint(10.0);
        release.slider.setSkewFactorFromMidPoint(150.0);
    }

    static void configure(NodePropertySliderRow& row, double minimum, double maximum,
            double defaultValue, String suffix, double step, double fineStep) {
        row.slider.setRange(minimum, maximum, 0.001);
        row.configureValuePresentation(
                [suffix](double value) {
                    return String(value, 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".")
                            + (suffix == ":1" ? "" : " ") + suffix;
                },
                [suffix](const String& text) { return parsePropertyNumber(text, suffix); },
                defaultValue, step, fineStep,
                "Shift-drag or Shift-arrow for fine adjustment. Click the value to type; double-click to reset.");
    }

    static void layoutCompactRow(
            NodePropertySliderRow& row,
            Rectangle<int>& available) {
        row.setBounds(available.removeFromTop(PropertyControlMetrics::compactRowHeight));
        available.removeFromTop(PropertyControlMetrics::rowGap);
    }

    void configureRows() {
        for (auto* row : propertyRows()) {
            row->setCompactLayout(true);
            row->slider.setComponentID("compressorEditor." + row->parameterId());
            row->value.setComponentID("compressorEditor." + row->parameterId() + ".value");
            row->mirrorPreviewInto(node, NodeKind::Compressor);
        }
    }

    std::array<NodePropertySliderRow*, 5> propertyRows() {
        return { &threshold, &ratio, &attack, &release, &makeup };
    }

    std::array<const NodePropertySliderRow*, 5> propertyRows() const {
        return { &threshold, &ratio, &attack, &release, &makeup };
    }

    Rectangle<float> previewBounds() const {
        return { 18.f, 52.f, (float) getWidth() - 36.f, (float) kPreviewHeight };
    }

    NodeEditorCommands& commands;
    NodeEditorPresentation& presentation;
    Node node;
    ExpandedEditorChrome chrome;
    PropertyGroupLabel dynamicsGroup { "Dynamics" };
    PropertyGroupLabel timingGroup { "Timing / output" };
    NodePropertySliderRow threshold;
    NodePropertySliderRow ratio;
    NodePropertySliderRow attack;
    NodePropertySliderRow release;
    NodePropertySliderRow makeup;
};

class CompressorNodeEditor final : public NodeEditor {
public:
    explicit CompressorNodeEditor(const NodeEditorContext& context) :
            editor(context.commands, context.presentation) {}

    Component& component() override { return editor; }
    void bind(const Node& node) override { editor.setNode(node); }
    void renderOpenGL(float) override {}
    void appendAutomationState(DynamicObject& state) const override {
        state.setProperty("effectParameters", editor.automationState());
    }
    Rectangle<float> panelBoundsForAutomation() const override {
        return editor.getLocalBounds().toFloat();
    }
    void releaseOpenGLResources() override {}

private:
    CompressorEditorComponent editor;
};

class CompressorNodeEditorFactory final : public NodeEditorFactory {
public:
    std::unique_ptr<NodeEditor> create(
            const Node&,
            const NodeEditorContext& context) const override {
        return std::make_unique<CompressorNodeEditor>(context);
    }
};

}

std::unique_ptr<NodeEditorFactory> createCompressorNodeEditorFactory() {
    return std::make_unique<CompressorNodeEditorFactory>();
}

}
