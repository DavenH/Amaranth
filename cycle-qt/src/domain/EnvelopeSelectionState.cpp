#include <utility>

#include <App/CycleMorphDocument.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>
#include <Audio/Multisample.h>
#include <Audio/PitchedSample.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Inter/EnvelopePointerInteraction.h>
#include <Inter/MorphPositioner.h>
#include <UI/IConsole.h>
#include <Util/CycleEnums.h>

#include "EnvelopeSelectionState.h"

namespace CycleQt {

struct EnvelopeSelectionState::Lifetime {
    bool alive { true };
    std::uint64_t serial {};
};

EnvelopeSelectionState::Turn::Turn(std::shared_ptr<Lifetime> lifetime, std::uint64_t serial) :
        lifetime (std::move(lifetime))
    ,   serial   (serial) {
}

bool EnvelopeSelectionState::Turn::alive() const { return lifetime->alive; }
bool EnvelopeSelectionState::Turn::current() const { return alive() && lifetime->serial == serial; }

bool EnvelopeSelectionState::PreparedUpdate::retiresInput() const {
    return kind == Kind::Rejected || kind == Kind::Binding;
}

EnvelopeSelectionState::EnvelopeSelectionState(SingletonRepo& repo, SessionHistory& history,
        std::function<void(const EnvelopeSelectionChange&)> completed,
        std::function<bool(const MeshLibrary::LayerTarget&)> accepted) :
        library     (repo.get<MeshLibrary>("MeshLibrary"))
    ,   settings    (repo.get<Settings>("Settings"))
    ,   positioner  (repo.getMorphPosition())
    ,   audio       (repo.get<SynthAudioSource>("SynthAudioSource").getLock())
    ,   repository  (repo)
    ,   history     (history)
    ,   dimensions  (Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue)
    ,   lifetime    (std::make_shared<Lifetime>())
    ,   coordinates (history)
    ,   cache       (library, dimensions, true, false)
    ,   selection   (library, history, coordinates,
                     { settings.getGlobalSettingValue(AppSettings::CurrentEnvGroup), dimensions, false })
    ,   view        (cache, selection, dimensions, { 0.f, juce::MathConstants<float>::sqrt2 })
    ,   source      (repo, cache, view, dimensions, [this] { copySelection(); },
                    [this, accept = std::move(accepted)](const MeshLibrary::LayerTarget& target) {
        const auto turn = currentTurn();
        return (!accept || accept(target)) && turn.current();
    })
    ,   completed   (std::move(completed)) {
}

EnvelopeSelectionState::~EnvelopeSelectionState() { close(); }

EnvelopeSelectionState::Turn EnvelopeSelectionState::beginTurn() { return { lifetime, ++lifetime->serial }; }
EnvelopeSelectionState::Turn EnvelopeSelectionState::currentTurn() const { return { lifetime, lifetime->serial }; }
void EnvelopeSelectionState::close() {
    lifetime->alive = false;
    discardDecoration();
}

void EnvelopeSelectionState::shutdown() {
    close();
    source.retire();
}

bool EnvelopeSelectionState::bound() const { return source.bound(); }
bool EnvelopeSelectionState::admitted() const { return source.admitted(); }

bool EnvelopeSelectionState::sameTarget(const MeshLibrary::LayerTarget& first, const MeshLibrary::LayerTarget& second) {
    return first.generation == second.generation && first.slot == second.slot
            && first.group == second.group && first.layer == second.layer;
}

bool EnvelopeSelectionState::topologyAlias(const MeshPointMembership::Binding& binding) const {
    return sameTarget(binding.target, cache.target()) && binding.mesh == cache.mesh();
}

bool EnvelopeSelectionState::prepareTopologyBinding(const MeshPointMembership::Binding& binding, bool interactive) {
    const auto turn = currentTurn();
    if (topologyAlias(binding)) {
        if (!source.beginTopology(binding.target, binding.mesh)
                || !turn.current() || !source.checked(binding.target, binding.mesh)
                || (interactive && !admitted())) {
            return false;
        }
        clearTopologyInteraction();
    }
    return turn.current() && library.isLayerTarget(binding.target);
}

bool EnvelopeSelectionState::beginExternalTopology(const MeshPointMembership::Binding& binding) {
    if (!topologyAlias(binding)) {
        return true;
    }
    const auto durable = [&] {
        return library.isLayerTarget(binding.target)
                && library.getMesh(binding.target.group, binding.target.layer) == binding.mesh;
    };
    if (!durable()) {
        return false;
    }
    const auto turn = currentTurn();
    // Retire the matching borrow even when its old 2D source is unready.
    source.retire();
    if (!turn.current() || !topologyAlias(binding) || !durable()) {
        return false;
    }
    clearTopologyInteraction();
    return true;
}

void EnvelopeSelectionState::clearTopologyInteraction() {
    discardDecoration();
    cache.clearInteraction();
    view.resetBox();
}

void EnvelopeSelectionState::externalTopologyStored(const MeshPointMembership::Binding& binding) {
    if (topologyAlias(binding)) {
        cache.indexStorage();
    }
}

void EnvelopeSelectionState::retireExternalCubes(const MeshPointMembership::Binding& binding,
        const std::vector<VertCube*>& cubes) const {
    if (topologyAlias(binding)) {
        if (const auto collision = source.collider()) {
            for (auto* cube : cubes) {
                collision->retireCube(cube);
            }
        }
    }
}

void EnvelopeSelectionState::copySelection() {
    cache.copySelectionCoordinates(true);
    ++selectionRevision;
}

void EnvelopeSelectionState::prepareFrames() {
    cache.prepareSelectedFrames(source.links(), positioner.getMorphPosition());
    copySelection();
}

void EnvelopeSelectionState::installPreparedGeometry(const Rasterization::SnapshotView& snapshot,
        std::vector<Mesh2DSelection::DepthRange> ranges) {
    if (decoration && decoration->matches(cache.target(), cache.mesh(), snapshot, ranges)) {
        auto prepared = std::move(*decoration);
        decoration.reset();
        if (cache.installGeometry(std::move(prepared))) {
            return;
        }
    }
    decoration.reset();
    cache.copyGeometry(snapshot, std::move(ranges));
    ++geometryRevision;
}

void EnvelopeSelectionState::copyPreparedGeometry(bool framesChanged) {
    installPreparedGeometry(source.publication().snapshot, Mesh2DSelection::captureDepthRanges(dimensions, positioner));
    if (framesChanged) {
        prepareFrames();
    } else {
        copySelection();
    }
    source.prepareContext();
}

void EnvelopeSelectionState::clearBinding() {
    discardDecoration();
    source.invalidate();
    cache.clear();
    view.clearBinding();
    ++geometryRevision;
    ++selectionRevision;
}

void EnvelopeSelectionState::retireSource(const Turn& turn) {
    if (turn.current()) {
        clearBinding();
        source.retire();
    }
}

void EnvelopeSelectionState::awaitPrepared() { source.invalidate(); }

std::optional<EnvelopeSelectionProduct> EnvelopeSelectionState::prepareDecoration(
        const EnvelopeGraphicSource::Publication& next) {
    if (!source.accepts(next)) {
        discardDecoration();
        return std::nullopt;
    }
    auto* nextMesh = library.getCurrentMesh(next.group);
    auto ranges = Mesh2DSelection::captureDepthRanges(dimensions, positioner);
    const bool sameBinding = cache.mesh() == nextMesh && sameTarget(cache.target(), next.target);
    const bool cachedGeometry = sameBinding && cache.geometry()
            && &cache.snapshot().intercepts() == &next.snapshot.intercepts() && !cache.rangesChanged(ranges);
    if (cachedGeometry) {
        discardDecoration();
        return product();
    }
    if (!decoration || !decoration->matches(next.target, nextMesh, next.snapshot, ranges)) {
        decoration = cache.prepareGeometry(next.target, nextMesh, next.snapshot, std::move(ranges));
        if (!decoration->geometry) {
            discardDecoration();
            return std::nullopt;
        }
        ++geometryRevision;
    }
    auto result = product();
    result.geometry = decoration->geometry;
    result.selection = cache.displaySelection(*decoration);
    result.group = next.group;
    result.layer = next.layer;
    result.visible = presentationVisible();
    return result;
}

void EnvelopeSelectionState::discardDecoration() { decoration.reset(); }

EnvelopeSelectionState::PreparedUpdate EnvelopeSelectionState::beginPreparedUpdate(
        const EnvelopeGraphicSource::Publication& next) {
    if (!source.accepts(next)) {
        return { beginTurn(), next, PreparedUpdate::Kind::Rejected };
    }
    auto* nextMesh = library.getCurrentMesh(next.group);
    const bool changed = cache.mesh() != nextMesh || !sameTarget(cache.target(), next.target);
    const bool sameSnapshot = !changed && &cache.snapshot().intercepts() == &next.snapshot.intercepts();
    const auto kind = changed ? PreparedUpdate::Kind::Binding
            : sameSnapshot ? PreparedUpdate::Kind::SameSnapshot : PreparedUpdate::Kind::BoundSnapshot;
    return { sameSnapshot ? currentTurn() : beginTurn(), next, kind, nextMesh };
}

bool EnvelopeSelectionState::applyPreparedUpdate(const PreparedUpdate& update, const std::function<bool()>& current) {
    const auto turn = update.continuation;
    if (!turn.current() || (current && !current())) {
        return false;
    }
    if (update.kind == PreparedUpdate::Kind::Rejected) {
        retireSource(turn);
        return false;
    }
    const auto& next = update.publication;
    const bool changed = update.kind == PreparedUpdate::Kind::Binding;
    if (update.kind == PreparedUpdate::Kind::SameSnapshot) {
        source.adoptPrepared(next);
        if (factsPending) {
            return refreshFacts() == FactsUpdate::RetireSource;
        }
        const auto ranges = Mesh2DSelection::captureDepthRanges(dimensions, positioner);
        if (decoration && decoration->matches(cache.target(), cache.mesh(), next.snapshot, ranges)) {
            installPreparedGeometry(next.snapshot, ranges);
        }
        return false;
    }
    if (changed) {
        std::optional<PreparedMeshSelection::PreparedGeometry> staged;
        const auto ranges = Mesh2DSelection::captureDepthRanges(dimensions, positioner);
        if (decoration && decoration->matches(next.target, update.mesh, next.snapshot, ranges)) {
            staged = std::move(decoration);
        }
        clearBinding();
        source.retire();
        if (!turn.current() || (current && !current()) || !source.accepts(next)) {
            return false;
        }
        cache.bind(next.target, update.mesh);
        decoration = std::move(staged);
        const bool rebound = selection.bindGroup(next.group);
        jassert(rebound);
        if (!rebound) {
            return true;
        }
    }
    source.adoptPrepared(next);
    if (!source.selectedAdmitted()) {
        return true;
    }
    factsPending = false;
    copyPreparedGeometry(changed || (!selection.boxing()
            && (cache.selectionChanged() || cache.linksChanged(source.links()))));
    return false;
}

bool EnvelopeSelectionState::publishContext(std::shared_ptr<const VertexScalarContext> context, bool focused,
                                             const Turn& turn) {
    source.prepareContext(std::move(context));
    if (!turn.current() || !admitted()) {
        return false;
    }
    source.notify(focused);
    return turn.current() && admitted();
}

std::shared_ptr<const VertexScalarContext> EnvelopeSelectionState::clickReleaseContext() {
    if (library.getSelectedByType(cache.target().group).empty()) {
        return {};
    }
    prepareFrames();
    view.refreshBox();
    return source.captureContext();
}

bool EnvelopeSelectionState::applyPhase(const MeshLibrary::LayerTarget& target, Mesh* mesh,
                                        const PointListInteraction::Effects& phase) {
    if (phase.reduceDetail) {
        source.detail(true);
    } else if (phase.restoreDetail) {
        source.detail(false);
    }
    if (!phase.prepareLocal) {
        return false;
    }
    const bool prepared = source.prepare(target, mesh, phase.globalRefresh).prepared;
    if (prepared) {
        copyPreparedGeometry(false);
    }
    return prepared;
}

EnvelopeSelectionChange EnvelopeSelectionState::completeCoordinateRelease(
        const MeshLibrary::LayerTarget& target, Mesh* mesh, const CoordinateRelease& release, bool physicalRelease) {
    bool prepared = physicalRelease && source.finishMarkers(target, mesh).prepared;
    auto phase = source.effects(PointListInteraction::Phase::Release,
            release.releaseIntent, false, release.loweredDetail);
    const auto recorded = PointListInteraction::effects(PointListInteraction::Phase::History,
            { false, false, false, false, false, false, release.recorded });
    phase.globalRefresh |= recorded.globalRefresh;
    phase.prepareLocal = release.prepareLocal;
    prepared |= applyPhase(target, mesh, phase);
    return { target, prepared, phase.globalRefresh, false, false };
}

bool EnvelopeSelectionState::toggleMarker(const MeshLibrary::LayerTarget& target, Mesh* mesh,
                                          EnvelopeMarkerEditing::Marker marker, const Turn& turn) {
    if (!turn.current()) {
        return false;
    }
    EnvelopeEditSource::Completion result;
    {
        const juce::ScopedLock gate(audio);
        result = source.toggle(target, mesh, marker);
    }
    if (!turn.current() || !result.valid) {
        return false;
    }
    if (result.rejection != EnvelopeMarkerEditing::Rejection::None) {
        report(result.rejection);
        return false;
    }
    const auto callback = completed;
    if (callback) {
        callback({ target, result.prepared, result.globalRefresh, false, result.persisted });
    }
    return true;
}

std::optional<EnvelopeSelectionChange> EnvelopeSelectionState::finishMarkers(
        const MeshLibrary::LayerTarget& target, const Turn& turn) {
    const juce::ScopedLock gate(audio);
    if (!turn.current() || !admitted() || !sameTarget(target, cache.target())) {
        return std::nullopt;
    }
    const auto completion = source.finishMarkers(target, cache.mesh());
    return EnvelopeSelectionChange { target, completion.prepared, false, false, false };
}

void EnvelopeSelectionState::report(EnvelopeMarkerEditing::Rejection rejection) {
    const char* message = rejection == EnvelopeMarkerEditing::Rejection::SingleSelection ? "Select a single vertex"
            : rejection == EnvelopeMarkerEditing::Rejection::WaveDraw ? "Cannot set loop in wave draw mode" : nullptr;
    if (message != nullptr && repository.getConsolePtr() != nullptr) {
        repository.getConsolePtr()->write(message);
    }
}

bool EnvelopeSelectionState::prepareReplay() {
    return prepareReplay(coordinates.takeReplayedTarget());
}

bool EnvelopeSelectionState::prepareReplay(const std::optional<VertexCoordinateEdits::Target>& replayed) {
    const auto operation = history.operation();
    const auto turn = beginTurn();
    if (!replayed || !replayed->binding || !replayed->resolve || replayed->resolve() == nullptr) {
        return false;
    }
    const auto captured = *replayed->binding;
    bool prepared {};
    if (admitted() && sameTarget(captured, cache.target())) {
        const juce::ScopedLock gate(audio);
        prepared = source.prepare(captured, cache.mesh(), true).prepared;
        if (prepared) {
            copyPreparedGeometry(false);
        }
    }
    if (!turn.current() || !operation.valid()) {
        return false;
    }
    const auto callback = completed;
    if (callback) {
        callback({ captured, prepared, true, false, false });
    }
    return turn.current() && operation.valid();
}

EnvelopeSelectionState::FactsUpdate EnvelopeSelectionState::refreshFacts(bool geometryCurrent) {
    if (!bound()) {
        return FactsUpdate::RetireSource;
    }
    if (!admitted()) {
        factsPending = true;
        return FactsUpdate::Retained;
    }
    const auto ranges = Mesh2DSelection::captureDepthRanges(dimensions, positioner);
    const bool geometryChanged = cache.rangesChanged(ranges);
    const bool framesChanged = cache.selectionChanged() || cache.linksChanged(source.links());
    factsPending = (framesChanged && selection.boxing()) || (geometryChanged && !geometryCurrent);
    // New ranges can precede the producer's completed snapshot. Keep semantic
    // frame/scalar work here; Decoration owns that pending geometry capture.
    if (geometryChanged && geometryCurrent) {
        installPreparedGeometry(source.publication().snapshot, ranges);
    }
    if (framesChanged && !selection.boxing()) {
        if (!source.selectedAdmitted()) {
            return FactsUpdate::RetireSource;
        }
        prepareFrames();
        view.refreshBox();
        source.prepareContext();
    }
    return FactsUpdate::Retained;
}

bool EnvelopeSelectionState::presentationVisible() const {
    return PointOverlayPresentation::visible(
            settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) != 0, view.isMouseOver());
}

EnvelopeSelectionProduct EnvelopeSelectionState::product() const {
    EnvelopeSelectionProduct result;
    result.geometry = cache.geometry();
    result.selection = cache.publication(bound());
    auto overlay = selection.overlay(cache.logicalWorld(), view.highlightedEdge(), view.isMouseOver());
    if (!selectionOverlay || !(*selectionOverlay == overlay)) {
        selectionOverlay = std::make_shared<const SelectionOverlayPresentation::State>(std::move(overlay));
    }
    result.selectionOverlay = selectionOverlay;
    if (bound()) {
        result.currentVertexIndex = cache.indexOf(cache.current().vertex);
        result.currentCubeIndex = cache.cubeIndexOf(cache.current().cube);
    }
    result.geometryRevision = geometryRevision;
    result.selectionRevision = selectionRevision;
    result.group = cache.target().group;
    result.layer = cache.mesh() != nullptr ? cache.target().layer : -1;
    result.interceptIndex = cache.current().interceptIndex;
    result.freeIndex = cache.current().freeIndex;
    result.curveIndex = cache.current().curveIndex;
    result.loopIndex = source.markers().loopIndex;
    result.sustainIndex = source.markers().sustainIndex;
    result.pointSizeScale = settings.getGlobalSettingValue(AppSettings::PointSizeScale);
    result.valid = admitted();
    const int tool = settings.getGlobalSettingValue(AppSettings::Tool);
    const bool authoring = source.publication().envelope && (tool == Tools::Selector || tool == Tools::Pencil);
    result.leftEditingAvailable = result.valid && authoring;
    result.rightEditingAvailable = result.leftEditingAvailable;
    result.cursorKind = view.cursor(result.valid, result.valid, selection.boxing(), tool);
    result.visible = cache.geometry() != nullptr && presentationVisible();
    result.nearCurve = view.isNearCurve();
    result.loopApplicable = source.markers().loopApplicable;
    result.loopSelected = source.markers().loopSelected;
    result.sustainApplicable = source.publication().envelope && bound();
    result.sustainSelected = source.markers().sustainSelected;
    return result;
}

EnvelopeSelectionCounts EnvelopeSelectionState::operationCounts() const {
    EnvelopeSelectionCounts result;
    static_cast<PreparedMeshSelection::Counts&>(result) = cache.operationCounts();
    const auto sourceCounts = source.operationCounts();
    result.targetLookups += sourceCounts.targetLookups;
    result.localPreparations += sourceCounts.localPreparations;
    result.interceptCalculations += sourceCounts.interceptCalculations;
    result.markerEvaluations += sourceCounts.markerEvaluations;
    result.markerWrites += sourceCounts.markerWrites;
    result.markerSelectionOwnerCopies += sourceCounts.markerSelectionOwnerCopies;
    result.constraints = sourceCounts.constraints;
    result.topology = sourceCounts.topology;
    result.group = selection.operationCounts();
    result.selectionIndexVisits = selection.indexVisits();
    result.coordinateEdits = coordinates.operationCounts();
    return result;
}

juce::String EnvelopeSelectionState::pointerCoordinates(const PointPointerFeedback& pointer) const {
    if (!pointer.admitted || pointer.sequence != view.pointer().sequence || !admitted()) {
        return {};
    }
    const auto& publication = source.publication();
    std::optional<float> fundamental;
    if (const auto* sample = repository.get<Multisample>("Multisample").getCurrentSample()) {
        fundamental = static_cast<float>(sample->fundNote);
    }
    const EnvelopePointerInteraction::Readout readout {
        publication.group, pointer.world.x, publication.tempoSync, publication.effectiveScale,
        publication.duration.voiceLengthSeconds, publication.duration.beats,
        repository.get<CycleMorphDocument>("CycleMorphDocument").getCurrentMidiKey(), fundamental,
        static_cast<float>(repository.get<AudioHub>("AudioHub").getSampleRate())
    };
    return EnvelopePointerInteraction::coordinates(source.sampler(), readout);
}

PointPointerFeedback EnvelopeSelectionState::pointerFeedback() const { return view.pointer(); }

void EnvelopeSelectionState::directViewChanged(const PointInteractionContext& context) {
    if (bound()) {
        view.directViewChanged(context);
    }
}

void EnvelopeSelectionState::notifyingViewChanged(const PointInteractionContext& context) {
    if (bound()) {
        view.notifyingViewChanged(context);
    }
}

void EnvelopeSelectionState::synchronizeImplicitValue() {
    source.completeValue(cache.target(), cache.mesh());
}

void EnvelopeSelectionState::setScalarObserver(VertexScalarContext::Observer observer) {
    source.observe(std::move(observer));
}

void EnvelopeSelectionState::setEraseCommand(EraseSelectedCommand command) {
    source.setEraseCommand(std::move(command));
}

std::shared_ptr<const VertexScalarContext> EnvelopeSelectionState::scalarContext() const {
    return source.scalarContext();
}

}
