#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>

#include <App/TimeGraphicSource.h>

#include "CurveReshapeGesture.h"
#include "MeshPointDrag.h"
#include "MeshPointHoverView.h"
#include "MeshPencil.h"
#include "PointInteractionContext.h"
#include "PreparedMeshSelection.h"
#include "SelectionGesture.h"
#include "VertexScalarContext.h"

class MorphPositioner;
class Settings;
class SingletonRepo;

namespace CycleQt {

class TimeAuthoredView;

// Time source/storage admission, collider and captured inspector lifetime.
// Gestures and publication scheduling remain with TimePointEditor.
class TimeEditSource final {
public:
    struct Admission {
        MeshLibrary::LayerTarget target;
        Mesh* mesh {};
        bool bindingChanged {};
    };

    struct Callbacks {
        std::function<void(TimeGraphicSource::Status)> adoptLocal;
        std::function<void()> presentation;
    };

    TimeEditSource(SingletonRepo& repo, TimeAuthoredView& view, Callbacks callbacks);
    ~TimeEditSource();
    TimeEditSource(const TimeEditSource&) = delete;
    TimeEditSource& operator=(const TimeEditSource&) = delete;

    std::optional<Admission> inspect() const;
    void adopt(const TimeGraphicSource::Publication& prepared, bool bindingChanged,
               std::optional<PreparedMeshSelection::PreparedGeometry> geometry = {});
    void refreshFacts();
    void publishSelection(bool copyCoordinates);
    void prepareSelectedFrames();
    void awaitPrepared();
    void retireContext();
    void retireQuiet();
    void retire();
    bool bound() const;
    bool admitted() const;
    bool isPrepared() const { return ready; }
    const MeshLibrary::LayerTarget& target() const;
    Mesh* mesh() const;
    std::shared_ptr<CollisionDetector> collider() const { return collision; }
    TimeGraphicSource::Publication preparedCurrent() const;
    bool prepareBound();
    PointListInteraction::Effects effects(PointListInteraction::Phase phase, bool prepare,
                                          bool firstMove, bool loweredDetail) const;
    MeshPencil::Context pencilContext(const PointInteractionContext& context) const;
    bool active() const;
    void setParameterDetail(bool reduced);
    std::size_t boundPreparations() const;
    std::size_t targetLookupCount() const { return *targetLookups; }

    MeshSelectionGeometry::Links links() const;
    MorphPosition interactionMorph() const;
    VertexCoordinateEdits::Target coordinateTarget(const MeshLibrary::LayerTarget& captured, Vertex* vertex) const;
    VertexCoordinateEdits::Target captureCoordinateTarget(Vertex* vertex) const;
    MeshPointStorageView storageView() const;
    MeshPointDrag::Binding dragBinding();
    MeshPencil::Binding pencilBinding();
    std::optional<CurveReshapeGesture::MovingTargets> reshapeTargets(
            const CurveReshapeGesture::Target& captured, const PointInteractionContext& context);
    MeshPointDrag::Context dragContext(const PointInteractionContext& context, const Vertex2& world);
    SelectionGesture::Binding selectionBinding();

    void observe(VertexScalarContext::Observer observer);
    void setEraseCommand(EraseSelectedCommand command);
    void prepareContext();
    void retainContext();
    void notify(bool focused = false);
    VertexScalarContext::Context context() const;

private:
    std::optional<SelectionGesture::HandleCapture> captureSelection(
            const MeshLibrary::LayerTarget& captured, std::shared_ptr<CollisionDetector> collider);
    VertexScalarContext::Context captureContext();

    MeshLibrary& library;
    MorphPositioner& positioner;
    Settings& settings;
    TimeAuthoredView& view;
    TimeGraphicSource graphics;
    Callbacks callbacks;
    std::shared_ptr<std::size_t> targetLookups;
    std::shared_ptr<CollisionDetector> collision;
    VertexScalarContextPublisher scalar;
    bool ready {};
};

}
