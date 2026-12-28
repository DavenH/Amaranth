#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <Inter/MeshSelectionTransform.h>

#include "MeshPointDrag.h"
#include "PointInteractionContext.h"
#include "PointPointerFeedback.h"
#include "VertexScalarContext.h"
#include "FlatPointSource.h"
#include "FlatPointTypes.h"
#include "FlatPointInstallation.h"

class SingletonRepo;

namespace CycleQt {

class FlatPointCommandFrame;

// Shared flat point-list input and gesture orchestration. Source policy and
// retained cache/frame/scalar ownership live below this controller.
class FlatPointEditor {
public:
    using Context = PointInteractionContext;

    using Product = FlatPointProduct;

    using Change = FlatPointSource::Change;
    using Spec = FlatPointSpec;

    using Frames = FlatPointFrames;
    using PreparedInstallation = FlatPointInstallation;

    struct Counts {
        std::size_t geometryCopies {};
        std::size_t copiedPoints {};
        std::size_t selectionCopies {};
        std::size_t hitSearches {};
        std::size_t indexVisits {};
        std::size_t framePreparations {};
        std::size_t rawPreparations {};
        std::size_t detailDispatches {};
        std::size_t globalRefreshes {};
        std::size_t selectionNotifications {};
        std::size_t focusNotifications {};
        std::size_t reshapeWrites {};
        std::size_t coordinateWrites {};
        std::size_t pathCopies {};
        std::size_t copiedPathPoints {};
        std::size_t pencilFits {};
        std::size_t pencilPointVisits {};
        std::size_t selectedFrameCopies {};
        std::size_t marqueeQueries {};
        std::size_t groupIndexVisits {};
        MeshSelectionTransform::Counts group;
        MeshPointDrag::Counts drag;
    };

    FlatPointEditor(SingletonRepo& repo, SessionHistory& history, Spec spec, FlatPointSource source);
    virtual ~FlatPointEditor();
    FlatPointEditor(const FlatPointEditor&) = delete;
    FlatPointEditor& operator=(const FlatPointEditor&) = delete;

    int group() const;
    void refresh();
    void refreshPresentationMetadata();
    // Quiet owning products; the caller admits the authoritative source receipt.
    std::optional<PreparedInstallation> prepareInstallation(const MeshLibrary::LayerTarget& target,
                                                           const Rasterization::SnapshotView& raw);
    static bool notifyInstallation(const PreparedInstallation& installation);
    Product product() const;
    PointPointerFeedback pointerFeedback() const;
    double pointerPadding() const;
    Frames movingFrames() const;
    Counts operationCounts() const;
    bool hover(const Context& context);
    void leave();
    std::uint64_t press(const Context& context, const std::function<void(std::uint64_t)>& onAccepted = {});
    bool drag(const Context& context);
    bool release(const Context& context);
    bool finishInput();
    bool finishOwnedInput(std::uint64_t token);
    bool canEraseSelected() const;
    bool eraseSelected();
    void retire();
    bool ownsInput(std::uint64_t token) const;
    bool prepareReplay();
    void flushPending();
    bool hasPendingUpdates() const;
    void setScalarObserver(VertexScalarContext::Observer observer);
    VertexScalarContext::Context scalarContext() const;
    void directViewChanged(const Context& context);
    void notifyingViewChanged(const Context& context);

private:
    friend class FlatPointCommandFrame;
    std::uint64_t beginMeshChange(bool retainVertices);
    bool meshWritten(std::uint64_t ticket, const MeshLibrary::LayerTarget& target, const Mesh& mesh);
    bool notifyMeshSelection(std::uint64_t ticket);
    bool finishMeshChange(std::uint64_t ticket);
    bool finishMeshBinding(std::uint64_t ticket);
    bool abortMeshChange(std::uint64_t ticket);

    class Impl;
    std::unique_ptr<Impl> impl;
};

}
