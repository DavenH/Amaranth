#include "UI/NodeViewModule.h"

#include <functional>

namespace CycleV2 {

using namespace juce;

class NodeViewModuleRegistry::RegisteredModule final : public NodeViewModule {
public:
    using AttachmentResolver = std::function<std::optional<Point<float>>(const Node&, const String&)>;

    RegisteredModule(NodeKind kindToUse, NodeViewCapabilities capabilitiesToUse,
            AttachmentResolver attachmentResolverToUse = {}) :
            kind(kindToUse),
            viewCapabilities(std::move(capabilitiesToUse)),
            attachmentResolver(std::move(attachmentResolverToUse)) {
        if (viewCapabilities.hostedEditor) {
            viewCapabilities.expandedEditor = true;
        }
    }

    std::optional<Point<float>> attachmentWorldCentre(
            const Node& node,
            const String& semanticPortId) const override {
        return attachmentResolver ? attachmentResolver(node, semanticPortId) : std::nullopt;
    }

    const NodeViewCapabilities& capabilities() const override { return viewCapabilities; }
    const NodeEditorFactory* editorFactory() const override {
        return viewCapabilities.hostedEditor
                ? NodeEditorFactoryRegistry::instance().find(kind)
                : nullptr;
    }

    Rectangle<float> expandedEditorBounds(
            Rectangle<float> componentBounds,
            float minimumMargin) const override {
        const Rectangle<float> available = componentBounds.reduced(minimumMargin);
        Point<float> size {
            jmax(420.f, componentBounds.getWidth() * 0.90f),
            jmax(300.f, componentBounds.getHeight() * 0.90f)
        };
        if (viewCapabilities.expandedEditorScale.has_value()) {
            size = {
                    componentBounds.getWidth() * viewCapabilities.expandedEditorScale->x,
                    componentBounds.getHeight() * viewCapabilities.expandedEditorScale->y
            };
        }
        if (viewCapabilities.expandedEditorSize.has_value()) {
            size = *viewCapabilities.expandedEditorSize;
        }
        if (viewCapabilities.expandedEditorMaximumAspectRatio.has_value()
                && size.x / jmax(1.f, size.y)
                        > *viewCapabilities.expandedEditorMaximumAspectRatio) {
            size.x = size.y * *viewCapabilities.expandedEditorMaximumAspectRatio;
        }
        return Rectangle<float>(
                jmin(available.getWidth(), size.x),
                jmin(available.getHeight(), size.y)).withCentre(available.getCentre());
    }

    NodeKind kind;

private:
    NodeViewCapabilities viewCapabilities;
    AttachmentResolver attachmentResolver;
};

NodeViewModuleRegistry::NodeViewModuleRegistry() {
    genericModule = std::make_unique<RegisteredModule>(NodeKind::GenericProcessor, NodeViewCapabilities {});
    const auto add = [this](NodeKind kind, NodeViewCapabilities capabilities,
            RegisteredModule::AttachmentResolver attachmentResolver = {}) {
        modules.push_back(std::make_unique<RegisteredModule>(
                kind, std::move(capabilities), std::move(attachmentResolver)));
    };

    NodeViewCapabilities preview;
    preview.previewable = true;
    add(NodeKind::WaveSource, preview);
    add(NodeKind::ImageSource, preview);
    NodeViewCapabilities modulation = preview;
    modulation.hostedEditor = true;
    modulation.expandedEditorSize = Point<float>(260.f, 166.f);
    add(NodeKind::ModulationSource, modulation);
    modulation.previewable = false;
    modulation.expandedEditorSize = Point<float>(430.f, 370.f);
    add(NodeKind::ModulationTriple, modulation);

    NodeViewCapabilities voice = preview;
    voice.hostedEditor = true;
    voice.expandedEditorBlocksCanvas = false;
    voice.expandedEditorSize = Point<float>(520.f, 488.f);
    add(NodeKind::VoiceContext, voice);

    NodeViewCapabilities transform = preview;
    transform.expandedEditor = true;
    transform.expandedEditorBlocksCanvas = false;
    transform.expandedEditorSize = Point<float>(360.f, 144.f);
    add(NodeKind::Fft, transform);
    add(NodeKind::Ifft, transform);

    NodeViewCapabilities mesh = preview;
    mesh.hostedEditor = true;
    mesh.outputSideControl = true;
    mesh.expandedEditorScale = Point<float>(0.81f, 0.955f);
    mesh.expandedEditorMaximumAspectRatio = 1.65f;
    add(NodeKind::TrilinearMesh, mesh);
    add(NodeKind::SpectralLayer, preview);

    NodeViewCapabilities operation;
    operation.operationLayoutControl = true;
    add(NodeKind::Add, operation);
    add(NodeKind::Multiply, operation);

    const auto addCurve = [&add](
            NodeKind kind,
            Point<float> editorSize,
            bool outputSideControl = false) {
        NodeViewCapabilities curve;
        curve.previewable = true;
        curve.hostedEditor = true;
        curve.outputSideControl = outputSideControl;
        curve.expandedEditorSize = editorSize;
        add(kind, curve);
    };
    add(NodeKind::Envelope, mesh);
    addCurve(NodeKind::ImpulseResponse, { 1296.f, 430.f });
    addCurve(NodeKind::Waveshaper, { 766.f, 464.f });

    NodeViewCapabilities effect;
    effect.previewable = true;
    effect.hostedEditor = true;
    effect.expandedEditorSize = Point<float>(520.f, 520.f);
    add(NodeKind::Unison, effect);

    effect.expandedEditorSize = Point<float>(520.f, 520.f);
    add(NodeKind::Reverb, effect);

    effect.expandedEditorSize = Point<float>(520.f, 520.f);
    add(NodeKind::Delay, effect);

    effect.expandedEditorSize = Point<float>(520.f, 600.f);
    add(NodeKind::Compressor, effect);

    effect.expandedEditorSize = Point<float>(620.f, 550.f);
    add(NodeKind::Equalizer, effect);
}

const NodeViewModuleRegistry& NodeViewModuleRegistry::instance() {
    static const NodeViewModuleRegistry registry;
    return registry;
}

const NodeViewModule& NodeViewModuleRegistry::moduleFor(NodeKind kind) const {
    for (const auto& module : modules) {
        if (module->kind == kind) {
            return *module;
        }
    }
    return *genericModule;
}

}
