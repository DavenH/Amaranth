#include <utility>

#include <App/CycleLayerGroups.h>
#include <App/CycleMorphDocument.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/VertCube.h>

#include "TimeAuthoringState.h"

namespace CycleQt {

TimeAuthoringState::TimeAuthoringState(SingletonRepo& repo) :
        library  (repo.get<MeshLibrary>("MeshLibrary"))
    ,   morph    (repo.get<CycleMorphDocument>("CycleMorphDocument"))
    ,   graphics (repo) {
}

int TimeAuthoringState::selectedLayer() const {
    const auto& group = library.getLayerGroup(LayerGroups::GroupTime);
    return juce::isPositiveAndBelow(group.current, group.size()) ? group.current : -1;
}

Mesh* TimeAuthoringState::mesh() const {
    const int index = selectedLayer();
    return index >= 0 ? library.getLayerGroup(LayerGroups::GroupTime).layers[static_cast<std::size_t>(index)].mesh : nullptr;
}

int TimeAuthoringState::selectedVertex() const {
    const int index = selectedLayer();
    return juce::isPositiveAndBelow(index, int(vertices.size())) ? vertices[static_cast<std::size_t>(index)] : -1;
}

Vertex* TimeAuthoringState::vertex() const {
    const auto* current = mesh();
    const int index = selectedVertex();
    return current != nullptr && juce::isPositiveAndBelow(index, current->getNumVerts()) ? current->getVerts()[index] : nullptr;
}

int TimeAuthoringState::vertexCount() const {
    const auto* current = mesh();
    return current != nullptr ? current->getNumVerts() : 0;
}

int TimeAuthoringState::cubeCount() const {
    const auto* current = mesh();
    return current != nullptr ? current->getNumCubes() : 0;
}

AuthoredVertex TimeAuthoringState::selectedVertexValues() const {
    const auto* current = vertex();
    if (current == nullptr) {
        return {};
    }
    return { current->values[Vertex::Time], current->values[Vertex::Red], current->values[Vertex::Blue],
             current->values[Vertex::Phase], current->values[Vertex::Amp] };
}

std::optional<CubeSelectionSnapshot> TimeAuthoringState::selectedCube() const {
    return inspectAuthoringSelection(
            library.getSelectedByType(LayerGroups::GroupTime), morph.getMorphPosition(), false).cube;
}

bool TimeAuthoringState::canSelectVertex(int index) const {
    return mesh() != nullptr && juce::isPositiveAndBelow(index, mesh()->getNumVerts());
}

void TimeAuthoringState::selectVertex(int index) {
    vertices[static_cast<std::size_t>(selectedLayer())] = index;
    library.getSelectedByType(LayerGroups::GroupTime).assign(1, vertex());
}

bool TimeAuthoringState::clearSelection() {
    auto& selected = library.getSelectedByType(LayerGroups::GroupTime);
    const bool changed = !selected.empty();
    selected.clear();
    return changed;
}

void TimeAuthoringState::rememberReplayedVertex(int layer, int index) {
    vertices[static_cast<std::size_t>(layer)] = index;
}

void TimeAuthoringState::rememberVertex(const MeshLibrary::LayerTarget& target, int index) {
    if (target.group == LayerGroups::GroupTime && library.isLayerTarget(target)
            && juce::isPositiveAndBelow(target.layer, int(vertices.size()))) {
        vertices[static_cast<std::size_t>(target.layer)] = index;
    }
}

bool TimeAuthoringState::canEditAmplitude() const {
    return status == TimeGraphicSource::Status::Ready && vertex() != nullptr;
}

AmplitudeEdits::Target TimeAuthoringState::amplitudeTarget() const {
    const juce::ScopedLock lock(library.getLock());
    auto* owner = &library;
    const auto target = library.currentLayerTarget(LayerGroups::GroupTime);
    const int index = selectedVertex();
    const auto* expected = vertex();
    const auto resolve = [owner, target, index, expected]() -> Vertex* {
        return owner->resolveVertexTarget(target, index, expected);
    };
    return { resolve, target.layer, index };
}

void TimeAuthoringState::refreshEligibility() {
    status = graphics.inspectCurrent().status;
}

bool TimeAuthoringState::observeBinding() {
    auto* current = mesh();
    return std::exchange(observedMesh, current) != current;
}

void TimeAuthoringState::reconcileDocument() {
    names.clear();
    vertices.clear();
    for (const auto& layer : library.getLayerGroup(LayerGroups::GroupTime).layers) {
        const auto fallback = "Layer " + juce::String(int(names.size()) + 1);
        names.push_back(layer.mesh != nullptr ? layer.mesh->getName().toStdString() : fallback.toStdString());
        vertices.push_back(layer.mesh != nullptr && layer.mesh->getNumVerts() > 0 ? 0 : -1);
    }
    observeBinding();
}

void TimeAuthoringState::membershipAccepted(SourceLayerMembership::Kind kind, int layer) {
    if (kind == SourceLayerMembership::Kind::Append) {
        names.emplace_back();
        vertices.push_back(-1);
    } else if (kind == SourceLayerMembership::Kind::Erase) {
        names.erase(names.begin() + layer);
        vertices.erase(vertices.begin() + layer);
    } else {
        names.front().clear();
        vertices.front() = -1;
    }
}

void TimeAuthoringState::membershipChanged(const SourceLayerMembership::Result& result) {
    const auto& group = library.getLayerGroup(LayerGroups::GroupTime);
    if (result.kind != SourceLayerMembership::Kind::Erase) {
        const int index = result.kind == SourceLayerMembership::Kind::Append ? group.size() - 1 : 0;
        names[static_cast<std::size_t>(index)] = group.layers[static_cast<std::size_t>(index)].mesh->getName().toStdString();
    }
    refreshEligibility();
    observeBinding();
}

void TimeAuthoringState::replacementAccepted(const MeshLibrary::LayerTarget& target, const Mesh& incoming) {
    names[static_cast<std::size_t>(target.layer)] = incoming.getName().toStdString();
    vertices[static_cast<std::size_t>(target.layer)] = incoming.getNumVerts() > 0 ? 0 : -1;
}

}
