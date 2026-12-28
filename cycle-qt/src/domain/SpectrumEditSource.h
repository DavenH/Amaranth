#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

#include <App/SpectrumGraphicSource.h>

#include "PreparedMeshSelection.h"
#include "MeshPencil.h"
#include "SpectrumPointDrag.h"
#include "SurfaceEditEffects.h"
#include "VertexScalarContext.h"

class MorphPositioner;
class Settings;
class SingletonRepo;

namespace CycleQt {

class SpectrumAuthoredView;

// Captured Spectrum source and inspector identity. Input receipts, gesture
// ordering, topology and preparation intent remain with their existing owners.
class SpectrumEditSource final {
public:
    struct Prepared {
        SpectrumGraphicSource::Publication publication;
        std::uint64_t rawRevision {};
        std::uint64_t scratchRevision {};
    };

    struct Admission {
        Mesh* mesh {};
        bool bindingChanged {};
    };

    struct Callbacks {
        std::function<bool(const Prepared&)> adoptLocal;
        std::function<void(bool)> changed;
        std::function<bool()> opposite;
        std::function<void(const MeshLibrary::LayerTarget&, bool, bool)> completed;
    };

    struct Counts {
        SpectrumGraphicSource::Counts graphics;
        std::size_t boundPreparations {};
        std::size_t selectionNotifications {};
        std::size_t focusNotifications {};
    };

    SpectrumEditSource(SingletonRepo& repo, PreparedMeshSelection& cache, SpectrumAuthoredView& view,
                       Callbacks callbacks);
    ~SpectrumEditSource();
    SpectrumEditSource(const SpectrumEditSource&) = delete;
    SpectrumEditSource& operator=(const SpectrumEditSource&) = delete;

    std::optional<Admission> inspect(const Prepared& next) const;
    void adopt(const Prepared& next, bool bindingChanged);
    void awaitPrepared();
    // Quiet source revocation and foreign inspector notification are separate
    // phases so the parent preserves its original retirement ordering.
    void retire();
    void retireContext();
    void retireQuiet();
    bool bound() const;
    bool displayBound() const;
    bool admitted() const;
    bool isPrepared() const { return ready; }
    bool active() const;
    MeshSelectionGeometry::Links links() const;
    MorphPosition interactionMorph() const;
    std::shared_ptr<CollisionDetector> collider() const { return collision; }
    const Prepared& prepared() const { return current; }
    SpectrumGraphicSource::Publication preparedCurrent() const;
    std::function<bool()> captureCurrent() const;
    VertexCoordinateEdits::Target captureCoordinateTarget(Vertex* vertex) const;
    std::function<VertexCoordinateEdits::Target(Vertex*)> coordinateTargets() const;
    MeshPointDrag::Context dragContext(const PointInteractionContext& context) const;
    MeshPencil::Context pencilContext(const PointInteractionContext& context) const;
    SelectionGesture::Binding selectionBinding(std::function<std::optional<SelectionGesture::HandleCapture>()> handle);
    std::optional<SelectionGesture::HandleCapture> captureHandle(const SelectionTransform::Pivots& pivots,
            const std::optional<std::array<Vertex2, 4>>& cornersStart);
    SurfaceEditEffects::Source editSource() const;
    void completeSelectionRelease();

    void observe(VertexScalarContext::Observer observer);
    void setEraseCommand(EraseSelectedCommand command);
    void prepareContext();
    void notify(bool focused);
    VertexScalarContext::Context context() const;
    Counts operationCounts() const;

private:
    struct Lifetime;

    std::function<SpectrumEditSource*()> resolver() const;
    VertexScalarSource scalarPolicy() const;
    VertexScalarContext::Context captureContext();
    VertexScalarContext::Preparation prepareOwned(bool global);

    MeshLibrary& library;
    Settings& settings;
    MorphPositioner& positioner;
    PreparedMeshSelection& cache;
    SpectrumAuthoredView& view;
    SpectrumGraphicSource graphics;
    Callbacks callbacks;
    std::shared_ptr<Lifetime> lifetime;
    std::shared_ptr<CollisionDetector> collision;
    VertexScalarContextPublisher scalar;
    Prepared current;
    Counts counts;
    bool ready {};
};

}
