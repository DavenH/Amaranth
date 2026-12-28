#pragma once

#include <cstddef>
#include <functional>
#include <vector>

#include <App/SpectrumGraphicSource.h>

#include "PointInteractionContext.h"
#include "SurfacePointDrag.h"

namespace CycleQt {

// Retained Spectrum moving frames over the composition's shared inverse/effects.
// Selection/admission stay with SpectrumPointSelection; shared cores own motion.
class SpectrumPointDrag final {
public:
    using Source = SurfaceEditEffects::Source;

    struct Frames {
        const std::vector<VertexFrame>& xy;
        const std::vector<VertexFrame>& horizontal;
        const std::vector<VertexFrame>& all;
    };

    SpectrumPointDrag(SessionHistory& history, Settings& settings, const Dimensions& dimensions,
                      VertexCoordinateEdits& edits, SurfaceEditEffects& effects);
    ~SpectrumPointDrag();
    SpectrumPointDrag(const SpectrumPointDrag&) = delete;
    SpectrumPointDrag& operator=(const SpectrumPointDrag&) = delete;

    void prepareFrames(const Mesh2DSelection::Current& current, const MorphPosition& interaction,
                       MeshSelectionGeometry::Links links);
    bool clearPreparedFrames();
    static MeshPointDrag::Context context(const PointInteractionContext& input,
            const SpectrumGraphicSource::Publication& publication, std::vector<Vertex*>& selected,
            const MorphPosition& interaction, const MorphPosition& owner, MeshSelectionGeometry::Links links);
    bool capture(MeshPointDrag::Binding binding, const Mesh2DSelection::Current& trailing,
                 const MeshPointDrag::Context& context, Source source,
                 const std::function<bool()>& captureCurrent,
                 MeshPointDrag::Origin origin = MeshPointDrag::Origin::Selection);
    void setCurrent(Vertex* vertex, VertCube* cube);
    MeshPointDrag::Movement move(const MeshPointDrag::Context& context,
                                const std::function<bool()>& firstTouch);
    bool refreshMovement(const MeshPointDrag::Movement& movement);
    bool finish(const std::function<bool()>& physicalUp = {});
    void abandonQuiet();
    bool captured() const;
    bool creationOrigin() const;
    bool moved() const;
    Frames movingFrames() const;
    MeshPointDrag::Counts operationCounts() const;

private:
    Dimensions m_dimensions;
    std::size_t m_framePreparations {};
    std::vector<VertexFrame> m_xy;
    std::vector<VertexFrame> m_horizontal;
    std::vector<VertexFrame> m_all;
    SurfacePointDrag m_drag;
};

}
