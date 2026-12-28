#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>

#include "CurveReshapeGesture.h"
#include "EnvelopeSelectionState.h"
#include "MeshPointDrag.h"
#include "MeshPencil.h"
#include "EnvelopePencilController.h"

namespace CycleQt {

class EnvelopeTopology;

// One Envelope physical input/receipt owner over retained typed state and the
// existing neutral editing children. No source readiness or paint cache lives here.
class EnvelopeInput final {
public:
    using Context = PointInteractionContext;
    using Marker = EnvelopeMarkerEditing::Marker;

    EnvelopeInput(EnvelopeSelectionState& state, EnvelopeTopology& topology);
    ~EnvelopeInput();
    EnvelopeInput(const EnvelopeInput&) = delete;
    EnvelopeInput& operator=(const EnvelopeInput&) = delete;

    bool editing() const;
    std::uint64_t pressedToken() const;
    bool ownsInput(std::uint64_t token) const;
    bool hover(const Context& context);
    void leave();
    std::uint64_t press(const Context& context, const std::function<void(std::uint64_t)>& accepted = {});
    bool drag(const Context& context, std::uint64_t token);
    bool release(const Context& context, std::uint64_t token);
    bool finishInput();
    bool eraseSelected();
    bool cancelPress(std::uint64_t token);
    bool deselectAll();
    std::optional<MeshLibrary::LayerTarget> captureViewTarget(const Context& context);
    bool isViewTargetCurrent(const MeshLibrary::LayerTarget& target) const;
    bool viewPointer(const Context& context, const MeshLibrary::LayerTarget& target);
    bool completeViewRelease();
    std::uint64_t captureMarker();
    bool toggleMarker(std::uint64_t token, Marker marker);

    void retire(const EnvelopeSelectionState::Turn& turn);
    void awaitPrepared(const EnvelopeSelectionState::Turn& turn);
    void close();
    MeshPointDrag::Counts pointCounts() const;
    std::size_t curveWrites() const;
    MeshPencil::Counts pencilCounts() const;
    std::shared_ptr<const PencilPathPresentation::State> pencilPath() const;
    std::optional<bool> preparePencilReplay();

private:
    enum class Mode { Selection, Curve, Point, Group, GroupCompleting, Pencil };
    struct Receipt {
        std::uint64_t token {};
        MeshLibrary::LayerTarget target;
        Mesh* mesh {};
        std::uint64_t selectionRevision {};
        Mode mode { Mode::Selection };
    };

    static std::uint64_t abortPress(EnvelopeInput* owner, const EnvelopeSelectionState::Turn& turn,
                                    std::uint64_t token);
    PointListInteraction::SelectorAction action(const Context& context) const;
    bool dragCurve(const Context& context, std::uint64_t token);
    bool dragPoint(const Context& context, std::uint64_t token);
    bool dragGroup(const Context& context, std::uint64_t token);
    bool finishPoint(bool physicalRelease);
    bool finishGroup(bool physicalRelease);
    bool finishPencil(bool physicalRelease);
    bool finishReshape(bool physicalRelease);
    bool clearSelection(bool resetHover);
    void retireBinding();
    bool finishMarkers(const MeshLibrary::LayerTarget& target, const EnvelopeSelectionState::Turn& turn);

    EnvelopeSelectionState& state;
    EnvelopeTopology& topology;
    CurveReshapeGesture reshape;
    MeshPointDrag pointDrag;
    MeshPencil pencil;
    EnvelopePencilController pencilSource;
    Receipt pressReceipt;
    Receipt markerReceipt;
    std::uint64_t sequence {};
    VertCube* curveCube {};
};

}
