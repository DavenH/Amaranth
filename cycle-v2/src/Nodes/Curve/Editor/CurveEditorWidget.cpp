#include "Nodes/Curve/Editor/CurveEditorWidget.h"

#include "Nodes/Curve/Model/CurveNodeModels.h"

namespace CycleV2 {

CurveEditorWidget::CurveEditorWidget(NodeKind nodeKind) :
        kind    (nodeKind)
    ,   controller(createCurvePanelController(nodeKind)) {
    jassert(controller != nullptr);
}

CurveEditorWidget::CurveEditorWidget(bool shouldUseGuideResource) :
        kind    (NodeKind::GenericProcessor)
    ,   guideResource(shouldUseGuideResource)
    ,   controller(createGuideCurvePanelController()) {
    jassert(guideResource && controller != nullptr);
}

CurveEditorWidget::~CurveEditorWidget() = default;

Component* CurveEditorWidget::prepareExpandedPanelComponent(
        const Node& node,
        Rectangle<float> contentBounds) {
    ignoreUnused(contentBounds);

    if (!guideResource && node.kind != kind) {
        return nullptr;
    }

    syncFromNode(node);
    return controller->panelHostComponent();
}

Component* CurveEditorWidget::getExpandedPanelComponentIfCreated() {
    return controller->panelHostComponentIfCreated();
}

void CurveEditorWidget::setDelegate(CurvePanelControllerDelegate* delegate) {
    controller->setDelegate(delegate);
}

void CurveEditorWidget::setControlValues(
        bool enabled,
        float firstValue,
        float secondValue,
        float thirdValue,
        int menuId) {
    controller->setControlValues(enabled, firstValue, secondValue, thirdValue, menuId);
}

void CurveEditorWidget::setEnvelopeBipolar(bool bipolar) {
    if (auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get())) {
        envelope->setBipolar(bipolar);
        ++previewPresentationRevision;
    }
}

void CurveEditorWidget::setEnvelopeLogarithmic(bool shouldUseLogarithmicScale) {
    if (auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get())) {
        envelope->setLogarithmic(shouldUseLogarithmicScale);
    }
}

Component* CurveEditorWidget::envelopeMorphSurfaceComponent() {
    if (auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get())) {
        return envelope->morphSurfaceComponent();
    }
    return nullptr;
}

void CurveEditorWidget::prepareEnvelopeMorphSurface(int axis, const MorphPosition& morph) {
    if (auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get())) {
        envelope->prepareMorphSurface(axis, morph);
    }
}

void CurveEditorWidget::renderEnvelopeMorphSurface(Rectangle<float> bounds, float scaleFactor) {
    if (auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get())) {
        envelope->renderMorphSurface(bounds, scaleFactor);
    }
}

void CurveEditorWidget::setEditGestureActive(bool active) {
    controller->setEditGestureActive(active);
}

void CurveEditorWidget::setPreviewMorphPosition(std::optional<MorphPosition> position) {
    if (controller->setPreviewMorphPosition(std::move(position))) {
        ++previewPresentationRevision;
    }
}

void CurveEditorWidget::setEditorMorphPosition(int axis, float value) {
    if (controller->setEditorMorphPosition(axis, value)) {
        ++previewPresentationRevision;
    }
}

void CurveEditorWidget::restoreEditorMorphGesture() {
    if (controller->restoreEditorMorphGesture()) {
        ++previewPresentationRevision;
    }
}

std::optional<MorphPosition> CurveEditorWidget::effectiveMorphPosition() const {
    return controller->effectiveMorphPosition();
}

Rectangle<float> CurveEditorWidget::panelContentBounds(Rectangle<float> frame) const {
    return controller->panelContentBounds(frame);
}

void CurveEditorWidget::setEnvelopeDimensions(int count, bool yellowLinked) {
    if (auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get())) {
        envelope->setDimensions(count, yellowLinked);
    }
}

void CurveEditorWidget::setEnvelopeAxisLinks(bool redLinked, bool blueLinked) {
    if (auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get())) {
        envelope->setAxisLinks(redLinked, blueLinked);
    }
}

void CurveEditorWidget::fitEnvelopeVerticalRange() {
    if (auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get())) {
        envelope->fitVerticalRange();
        ++previewPresentationRevision;
    }
}

void CurveEditorWidget::resetEnvelopeVerticalRange() {
    if (auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get())) {
        envelope->resetVerticalRange();
        ++previewPresentationRevision;
    }
}

void CurveEditorWidget::setImpulseResponseAudioResource(
        const AudioSampleResource* resource) {
    if (auto* impulseResponse =
            dynamic_cast<ImpulseResponseCurvePanelController*>(controller.get())) {
        impulseResponse->setAudioResource(resource);
    }
}

void CurveEditorWidget::zoomImpulseResponseToAttack() {
    if (auto* impulse = dynamic_cast<ImpulseResponseCurvePanelController*>(
                controller.get())) {
        impulse->zoomToAttack();
    }
}

void CurveEditorWidget::resetImpulseResponseZoom() {
    if (auto* impulse = dynamic_cast<ImpulseResponseCurvePanelController*>(
                controller.get())) {
        impulse->resetZoom();
    }
}

void CurveEditorWidget::syncFromNode(const Node& node) {
    if (guideResource || node.kind != kind) {
        return;
    }

    controller->syncFromNode(node);
}

void CurveEditorWidget::restoreFromNode(const Node& node) {
    controller->restoreFromNode(node);
}

void CurveEditorWidget::syncGuideContext(const NodeGraph& graph, const Node& node) {
    controller->syncGuideContext(graph, node);
}

void CurveEditorWidget::syncFromGuideResource(
        const GuideCurveResource& guide,
        const GuideHeatmapAssetPtr& heatmap) {
    if (!guideResource) {
        return;
    }
    controller->syncFromGuideResource(guide, heatmap);
    controller->setControlValues(
            guide.enabled,
            guide.noise,
            guide.dcOffset,
            guide.phase,
            0);
}

void CurveEditorWidget::renderExpandedPanelOpenGL(
        const Node& node,
        Rectangle<float> bounds,
        Rectangle<float> clipBounds,
        float scaleFactor) {
    if (!guideResource && node.kind != kind) {
        return;
    }

    controller->render(bounds, clipBounds, scaleFactor, previewPresentationRevision);
}

void CurveEditorWidget::renderGuideExpandedPanelOpenGL(
        Rectangle<float> bounds,
        Rectangle<float> clipBounds,
        float scaleFactor) {
    if (!guideResource) {
        return;
    }

    controller->render(bounds, clipBounds, scaleFactor, previewPresentationRevision);
}

bool CurveEditorWidget::renderGuidePreviewSnapshotOpenGL(
        Rectangle<float> bounds,
        float scaleFactor) {
    if (!guideResource) {
        return false;
    }

    return controller->renderPreview(bounds, scaleFactor, previewPresentationRevision);
}

bool CurveEditorWidget::renderPreviewSnapshotOpenGL(
        const Node& node,
        Rectangle<float> bounds,
        float scaleFactor) {
    if (!guideResource && node.kind != kind) {
        return false;
    }

    return controller->renderPreview(bounds, scaleFactor, previewPresentationRevision);
}

bool CurveEditorWidget::paintPreviewSnapshot(Graphics& g, Rectangle<float> bounds) const {
    return controller->paintPreviewSnapshot(g, bounds);
}

bool CurveEditorWidget::hasVisiblePreviewSnapshot() const {
    return controller->hasVisiblePreviewSnapshot();
}

uint64_t CurveEditorWidget::previewSnapshotRevision() const {
    return controller->previewSnapshotRevision();
}

bool CurveEditorWidget::paintExpandedSnapshot(Graphics& g, Rectangle<float> bounds) const {
    return controller->paintExpandedSnapshot(g, bounds);
}

void CurveEditorWidget::resetDocumentPresentation() {
    controller->resetDocumentPresentation();
    ++previewPresentationRevision;
}

void CurveEditorWidget::releaseSharedGlResources() {
    controller->releaseSharedGlResources();
}

int CurveEditorWidget::vertexCountForAutomation() const {
    return controller->vertexCountForAutomation();
}

var CurveEditorWidget::automationState() const {
    return controller->automationState();
}

std::vector<CurvePanelGridLine> CurveEditorWidget::verticalMajorGridLines() const {
    return controller->verticalMajorGridLines();
}

std::vector<CurvePreviewVertex> CurveEditorWidget::previewVertices() {
    return controller->previewVertices();
}

std::optional<FlatCurveVertex> CurveEditorWidget::pointPreview() {
    return controller->pointPreview();
}

String CurveEditorWidget::serializedMeshState() {
    return controller->serializedMeshState();
}

NodeModelStatePtr CurveEditorWidget::modelPublication() {
    return controller->modelPublication();
}

NodeModelStatePtr CurveEditorWidget::prepareModelPublication(uint64_t currentRevision) {
    return controller->prepareModelPublication(currentRevision);
}

uint64_t CurveEditorWidget::modelRevision() const {
    return controller->modelRevision();
}

uint64_t CurveEditorWidget::contentRevision() const {
    return controller->contentRevision();
}

std::vector<TrimeshCubePreviewVertex> CurveEditorWidget::morphPreviewVertices() const {
    return controller->morphPreviewVertices();
}

std::vector<TrimeshVertexParameter> CurveEditorWidget::selectedVertexParameters() const {
    return controller->selectedVertexParameters();
}

bool CurveEditorWidget::setSelectedVertexParameter(const String& parameterId, float normalizedValue) {
    return controller->setSelectedVertexParameter(parameterId, normalizedValue);
}

int CurveEditorWidget::selectedEnvelopeGuideCubeIndex() {
    auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get());
    return envelope != nullptr ? envelope->selectedGuideCubeIndex() : -1;
}

EnvelopeVertexPosition CurveEditorWidget::envelopeVertexPosition() {
    auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get());
    return envelope != nullptr ? envelope->envelopeVertexPosition() : EnvelopeVertexPosition {};
}

void CurveEditorWidget::selectEnvelopeVertex(int index) {
    if (auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get())) {
        envelope->selectEnvelopeVertex(index);
    }
}

float CurveEditorWidget::envelopeMorphValueAtY(float y) {
    auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get());
    return envelope != nullptr ? envelope->morphValueAtY(y) : 0.f;
}

bool CurveEditorWidget::hasSingleSelectedEnvelopeVertex() {
    auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get());
    return envelope != nullptr && envelope->hasSingleSelectedVertex();
}

bool CurveEditorWidget::selectedEnvelopeMarkerState(bool loopMarker) const {
    const auto* envelope = dynamic_cast<const EnvelopeCurvePanelController*>(controller.get());
    return envelope != nullptr && envelope->selectedMarkerState(loopMarker);
}

void CurveEditorWidget::toggleSelectedEnvelopeMarker(bool loopMarker) {
    if (auto* envelope = dynamic_cast<EnvelopeCurvePanelController*>(controller.get())) {
        envelope->toggleSelectedMarker(loopMarker);
    }
}

}
