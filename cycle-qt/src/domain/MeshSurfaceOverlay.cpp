#include <utility>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>
#include <Inter/MorphPositioner.h>
#include <Util/CycleEnums.h>

#include "MeshSurfaceOverlay.h"

namespace CycleQt {
namespace {

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

}

MeshSurfaceOverlay::MeshSurfaceOverlay(SingletonRepo& repo, Admission admission) :
        m_library    (repo.get<MeshLibrary>("MeshLibrary"))
    ,   m_positioner (repo.getMorphPosition())
    ,   m_settings   (repo.get<Settings>("Settings"))
    ,   m_depth      (repo)
    ,   m_admission  (std::move(admission)) {
}

bool MeshSurfaceOverlay::bound() const {
    return m_mesh != nullptr && m_admission && m_admission(m_target, m_mesh);
}

bool MeshSurfaceOverlay::admitted() const { return m_ready && bound(); }

void MeshSurfaceOverlay::indexStorage() {
    m_counts.indexVisits += m_cubeIndices.rebuild(m_mesh->getCubes());
    m_indexed = true;
}

bool MeshSurfaceOverlay::prepare(const Facts& facts) {
    if (facts.mesh == nullptr || !m_admission || !m_admission(facts.target, facts.mesh)) {
        retire();
        return false;
    }
    if (!sameTarget(m_target, facts.target) || m_mesh != facts.mesh) {
        retire();
        m_target = facts.target;
        m_mesh = facts.mesh;
    }
    if (!m_indexed) {
        indexStorage();
    }
    m_dimensions = facts.dimensions;
    m_phaseLimits = facts.phaseLimits;
    m_wraps = facts.wraps;
    m_ignoresTime = facts.ignoresTime;
    m_scratchesTime = facts.scratchesTime;
    m_selectedGroup = facts.selectedGroup.value_or(facts.target.group);
    m_scratch = facts.scratch;
    m_pairs.clear();
    const auto morph = interactionMorph();
    MeshSurfaceSelection::appendPairs(m_pairs, m_mesh->getCubes(),
            { m_dimensions, morph, m_wraps, facts.phaseLimits }, m_reduction);
    ++m_counts.slices;
    m_counts.cubeVisits += m_mesh->getCubes().size();
    const auto admission = [this](VertCube* cube) { return m_cubeIndices.indexOf(cube) >= 0; };
    m_product.paths = m_depth.prepareSurface(m_pairs, facts.paths, facts.scratch, admission);
    auto geometry = std::make_shared<PointOverlayPresentation::Geometry>();
    geometry->intercepts = m_product.paths->intercepts;
    m_freePoints.clear();
    if (facts.viewableRanges) {
        m_counts.viewableVisits += facts.viewableRanges->empty() ? 0 : m_mesh->getVerts().size();
        Mesh2DSelection::prepareViewable(m_freePoints, m_mesh->getVerts(), m_dimensions, *facts.viewableRanges);
        PointOverlayPresentation::copyViewable(geometry->viewable, m_freePoints);
    }
    m_counts.copiedPoints += geometry->intercepts.size() + geometry->viewable.size();
    ++m_counts.geometryCopies;
    m_product.geometry = std::move(geometry);
    auto parents = std::make_shared<std::vector<int>>();
    parents->reserve(m_pairs.size());
    for (const auto& pair : m_pairs) {
        parents->push_back(m_cubeIndices.indexOf(pair.parent));
    }
    m_product.pairCubes = std::move(parents);
    ++m_product.geometryRevision;
    m_ready = true;
    m_paintAvailable = true;
    refreshSelection(true);
    return true;
}

void MeshSurfaceOverlay::awaitPrepared() { m_ready = false; }

void MeshSurfaceOverlay::awaitStorageChange() {
    m_ready = false;
    m_indexed = false;
    m_cubeIndices.clear();
    m_depth.retire();
}

void MeshSurfaceOverlay::retireElements(const std::unordered_set<VertCube*>& cubes,
                                       const std::unordered_set<Vertex*>& vertices) {
    if (!cubes.empty()) {
        for (auto& pair : m_pairs) {
            ++m_counts.retiredPairVisits;
            if (cubes.find(pair.parent) != cubes.end()) {
                // Keep original cached slot numbers while revoking detached borrows.
                pair.parent = nullptr;
            }
        }
    }
    if (!vertices.empty()) {
        for (auto& point : m_freePoints) {
            ++m_counts.retiredFreeVisits;
            if (vertices.find(point.vert) != vertices.end()) {
                point.vert = nullptr;
            }
        }
    }
}

void MeshSurfaceOverlay::resumePrepared() { m_ready = bool(m_product.paths) && bound(); }

void MeshSurfaceOverlay::retire() {
    m_ready = false;
    m_indexed = false;
    m_paintAvailable = false;
    m_mesh = nullptr;
    m_target = {};
    // C1 retains numeric current slots across resets. Their storage admission
    // remains retired until a successor slice is prepared; no pointer survives.
    m_current.vertex = nullptr;
    m_current.cube = nullptr;
    m_pairs.clear();
    m_freePoints.clear();
    m_cubeIndices.clear();
    m_selected.clear();
    m_depth.retire();
    publishCurrent();
}

void MeshSurfaceOverlay::retireBinding(const MeshLibrary::LayerTarget& target) {
    if (sameTarget(m_target, target)) {
        retire();
    }
}

void MeshSurfaceOverlay::retireGroup(int group) {
    if (m_target.group == group) {
        retire();
    }
}

void MeshSurfaceOverlay::retireReplaced(int group, const Mesh* successor) {
    if (m_target.group == group && m_mesh != successor) {
        retire();
    }
}

void MeshSurfaceOverlay::refreshSelection(bool coordinatesChanged) {
    if (!admitted()) {
        return;
    }
    const auto& selected = m_library.getSelectedByType(m_selectedGroup);
    if (!coordinatesChanged && selected == m_selected) {
        return;
    }
    if (coordinatesChanged || selected != m_selected) {
        m_selected = selected;
        auto points = std::make_shared<PointOverlayPresentation::Points>();
        const std::vector<VertexFrame> empty;
        PointOverlayPresentation::copySelected(*points, selected,
                m_selectedFrames ? m_selectedFrames() : empty, m_dimensions, m_wraps);
        m_counts.selectedPoints += points->size();
        ++m_counts.selectionCopies;
        m_selectedPoints = std::move(points);
    }
    publishCurrent();
}

void MeshSurfaceOverlay::publishCurrent() {
    auto selection = std::make_shared<PointOverlayPresentation::Selection>();
    selection->selected = m_selectedPoints;
    if (m_ready) {
        selection->current = PointOverlayPresentation::currentPoint(
                m_pairs, m_freePoints, m_current.interceptIndex, m_current.freeIndex);
    }
    m_product.selection = std::move(selection);
    ++m_product.selectionRevision;
}

MeshSurfaceOverlay::Product MeshSurfaceOverlay::product() const {
    auto result = m_product;
    result.valid = admitted();
    result.visible = m_paintAvailable && bool(result.geometry) && PointOverlayPresentation::visible(
            m_settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) != 0, m_mouseOver);
    result.tagsVisible = m_paintAvailable && bool(result.paths) && m_mouseOver
            && m_settings.getGlobalSettingValue(AppSettings::DrawScales) != 0;
    result.pointSizeScale = m_settings.getGlobalSettingValue(AppSettings::PointSizeScale);
    return result;
}

MeshSurfaceOverlay::Counts MeshSurfaceOverlay::operationCounts() const {
    auto result = m_counts;
    result.paths = m_depth.counts();
    return result;
}

void MeshSurfaceOverlay::setView(const MeshSelectionGeometry::Viewport& viewport) { m_view = viewport; }

void MeshSurfaceOverlay::setPointer(const PointInteractionContext& context, Vertex2 pointer) {
    m_mouseOver = true;
    m_pointer = pointer;
    setView({ context.bounds, context.zoom, context.bounds.width, context.bounds.height });
}

MeshSurfaceOverlay::Hover MeshSurfaceOverlay::hover(const PointInteractionContext& context) {
    m_mouseOver = true;
    setView({ context.bounds, context.zoom, context.bounds.width, context.bounds.height });
    return locate(pointWorldPosition(context, { 0.f, 1.f }));
}

MeshSurfaceOverlay::Hover MeshSurfaceOverlay::locateLinked(Vertex2 pointer) { return locate(pointer); }
MeshSurfaceOverlay::Hover MeshSurfaceOverlay::locateRetained() { return locate(m_pointer, true); }

MeshSurfaceOverlay::Hover MeshSurfaceOverlay::locate(Vertex2 pointer, bool retained) {
    if (!(retained ? bound() : admitted()) || !m_view) {
        return {};
    }
    if (!m_indexed) {
        indexStorage();
    }
    m_pointer = pointer;
    ++m_counts.hitSearches;
    const auto result = MeshSurfaceSelection::locate(
            { m_pairs, m_freePoints, m_dimensions, *m_view,
              { [this](VertCube* cube) { return m_cubeIndices.indexOf(cube) >= 0; },
                [](Vertex* vertex) { return vertex != nullptr; } } },
            pointer, m_current, [this] { return interactionMorph(); });
    m_current = result.current;
    if (result.repaint) {
        publishCurrent();
    }
    return { true, result.changed, result.repaint };
}

void MeshSurfaceOverlay::leave() { m_mouseOver = false; }

std::vector<MeshSelectionGeometry::VertexMatch> MeshSurfaceOverlay::interceptsInBox(
        const MeshSelectionGeometry::Viewport& viewport, juce::Rectangle<int> box) {
    // The selection companion certifies its structural receipt. A canonical
    // preparation gap retains these indexed pairs; topology revokes the index.
    if (!m_indexed || m_mesh == nullptr) {
        return {};
    }
    return MeshSurfaceSelection::interceptsInBox(m_pairs, m_dimensions, interactionMorph(), viewport, box, {},
            { [this](VertCube* cube) { return m_cubeIndices.indexOf(cube) >= 0; }, {} }, &m_counts.marquee);
}

int MeshSurfaceOverlay::currentCubeIndex() const {
    if (!admitted()) {
        return -1;
    }
    return m_cubeIndices.indexOf(m_current.cube);
}

MorphPosition MeshSurfaceOverlay::interactionMorph() const {
    return Mesh2DSelection::interactionMorph(m_positioner, m_ignoresTime, m_scratchesTime, m_scratch.channel);
}

MorphPosition MeshSurfaceOverlay::selectionMorph() const { return interactionMorph(); }

void MeshSurfaceOverlay::setSelectedFrames(SelectedFrames frames) { m_selectedFrames = std::move(frames); }

bool MeshSurfaceOverlay::hasScratchDependency() const { return m_depth.hasScratchDependency(); }
bool MeshSurfaceOverlay::envelopeAffectsPaths(int group) const { return m_depth.envelopeAffectsDepth(group); }
bool MeshSurfaceOverlay::guideAffectsPaths(int channel) const { return m_depth.guideAffectsDepth(channel); }

}
