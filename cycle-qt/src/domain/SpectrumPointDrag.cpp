#include <utility>

#include "SpectrumPointDrag.h"

namespace CycleQt {

SpectrumPointDrag::SpectrumPointDrag(SessionHistory& history, Settings& settings, const Dimensions& dimensions,
        VertexCoordinateEdits& edits, SurfaceEditEffects& effects) :
        m_dimensions (dimensions)
    ,   m_drag       (history, settings, edits, effects) {
}

SpectrumPointDrag::~SpectrumPointDrag() = default;

void SpectrumPointDrag::prepareFrames(const Mesh2DSelection::Current& current,
        const MorphPosition& interaction, MeshSelectionGeometry::Links links) {
    Mesh2DSelection::prepareMovingFrames({ m_xy, m_horizontal, m_all }, current.cube, current.vertex,
            {}, m_dimensions, interaction, [this, links](VertCube* cube, Vertex* vertex) {
        return MeshSelectionGeometry::linkedTargets(cube, vertex, m_dimensions, links);
    });
    ++m_framePreparations;
}

bool SpectrumPointDrag::clearPreparedFrames() {
    if (m_drag.captured()) {
        return false;
    }
    m_xy.clear();
    m_horizontal.clear();
    m_all.clear();
    return true;
}

MeshPointDrag::Context SpectrumPointDrag::context(const PointInteractionContext& input,
        const SpectrumGraphicSource::Publication& publication, std::vector<Vertex*>& selected,
        const MorphPosition& interaction, const MorphPosition& owner, MeshSelectionGeometry::Links links) {
    const juce::Range<float> frequency(publication.frequencyMinimum, publication.frequencyMaximum);
    const auto& event = input.pointer;
    const auto& snapping = input.snapModifiers;
    MeshPointDrag::Context result {
        pointWorldPosition(input, frequency), { input.minorX, input.minorY },
        { event.modifiers.isCommandDown(), event.modifiers.isShiftDown(), event.modifiers.isAltDown() },
        event.leftButtonDown, event.rightButtonDown, selected, interaction, owner, links,
        [snapshot = publication.snapshot, frequency, selection = &selected,
         alt = snapping.isAltDown(), maximum = input.zoom.xMaximum](Vertex* vertex) {
            return alt && selection->size() == 1
                    ? MeshSelectionGeometry::adjacentPhaseLimits(
                            vertex, snapshot.intercepts(), Vertex::Phase, maximum, frequency)
                    : frequency;
        },
        publication.snapshot.wrapsVertices(), {}, { 0.f, 1.f }, false, true,
        PointListInteraction::Modifiers {
            snapping.isCommandDown(), snapping.isShiftDown(), snapping.isAltDown()
        }
    };
    return result;
}

bool SpectrumPointDrag::capture(MeshPointDrag::Binding binding, const Mesh2DSelection::Current& trailing,
        const MeshPointDrag::Context& context, Source source, const std::function<bool()>& captureCurrent,
        MeshPointDrag::Origin origin) {
    return m_drag.capture(std::move(binding), trailing.vertex, trailing.cube, m_dimensions,
            { m_xy, m_horizontal, m_all }, context, std::move(source), captureCurrent, origin);
}

void SpectrumPointDrag::setCurrent(Vertex* vertex, VertCube* cube) { m_drag.setCurrent(vertex, cube); }

MeshPointDrag::Movement SpectrumPointDrag::move(const MeshPointDrag::Context& context,
                                              const std::function<bool()>& firstTouch) {
    return m_drag.move(context, firstTouch);
}

bool SpectrumPointDrag::refreshMovement(const MeshPointDrag::Movement& movement) {
    return m_drag.refreshMovement(movement);
}

bool SpectrumPointDrag::finish(const std::function<bool()>& physicalUp) { return m_drag.finish(physicalUp); }

void SpectrumPointDrag::abandonQuiet() {
    m_drag.abandon();
    clearPreparedFrames();
}

bool SpectrumPointDrag::captured() const { return m_drag.captured(); }
bool SpectrumPointDrag::creationOrigin() const { return m_drag.creationOrigin(); }
bool SpectrumPointDrag::moved() const { return m_drag.moved(); }

SpectrumPointDrag::Frames SpectrumPointDrag::movingFrames() const { return { m_xy, m_horizontal, m_all }; }

MeshPointDrag::Counts SpectrumPointDrag::operationCounts() const {
    auto result = m_drag.operationCounts();
    result.framePreparations += m_framePreparations;
    return result;
}

}
