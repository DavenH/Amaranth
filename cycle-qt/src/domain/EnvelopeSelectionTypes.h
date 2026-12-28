#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

#include <App/EnvelopeGraphicSource.h>
#include <App/MeshLibrary.h>
#include <Inter/EnvelopeMarkerEditing.h>
#include <Inter/EnvelopePointConstraints.h>
#include <Inter/MeshSelectionTransform.h>
#include <UI/Presentation/PointOverlayPresentation.h>
#include <UI/Presentation/SelectionCursorPresentation.h>
#include <UI/Presentation/SelectionOverlayPresentation.h>

#include "PointInteractionContext.h"
#include "PointPointerFeedback.h"
#include "PreparedMeshSelection.h"
#include "MeshPointDrag.h"
#include "MeshPointMembership.h"
#include "MeshPencil.h"
#include "VertexScalarContext.h"

class SingletonRepo;

namespace CycleQt {

struct EnvelopeSelectionProduct {
    std::shared_ptr<const PointOverlayPresentation::Geometry> geometry;
    std::shared_ptr<const PointOverlayPresentation::Selection> selection;
    std::shared_ptr<const SelectionOverlayPresentation::State> selectionOverlay {};
    std::shared_ptr<const PencilPathPresentation::State> pencilPath;
    SelectionCursorPresentation::Kind cursorKind { SelectionCursorPresentation::Kind::Cross };
    std::uint64_t geometryRevision {};
    std::uint64_t selectionRevision {};
    std::uint64_t pressedToken {};
    int group { -1 };
    int layer { -1 };
    int currentVertexIndex { -1 };
    int currentCubeIndex { -1 };
    int interceptIndex {};
    int freeIndex {};
    int curveIndex {};
    int loopIndex { -1 };
    int sustainIndex { -1 };
    int pointSizeScale { 1 };
    bool valid {};
    bool visible {};
    bool nearCurve {};
    bool editing {};
    bool leftEditingAvailable {};
    bool rightEditingAvailable {};
    bool loopApplicable {};
    bool loopSelected {};
    bool sustainApplicable { true };
    bool sustainSelected {};
};

struct EnvelopeSelectionChange {
    MeshLibrary::LayerTarget target;
    bool prepared {};
    bool globalRefresh {};
    bool selectionChanged {};
    bool persisted {};
};

struct EnvelopeSelectionCounts : PreparedMeshSelection::Counts {
    std::size_t targetLookups {};
    std::size_t localPreparations {};
    std::size_t interceptCalculations {};
    std::size_t markerEvaluations {};
    std::size_t markerWrites {};
    std::size_t markerSelectionOwnerCopies {};
    std::size_t reshapeWrites {};
    MeshPointDrag::Counts pointDrag;
    EnvelopePointConstraints::Counts constraints;
    MeshSelectionTransform::Counts group;
    std::size_t selectionIndexVisits {};
    VertexCoordinateEdits::Counts coordinateEdits;
    MeshPointMembership::Counts membership;
    EnvelopeMarkerEditing::TopologyCounts topology;
    MeshPencil::Counts pencil;
};

}
