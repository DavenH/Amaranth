#pragma once

#include <cstdint>
#include <optional>

#include <App/MeshLibrary.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>

class GraphicRasterizer;
class Mesh;
class SingletonRepo;

// Selected authored Time cross-section over the original repository rasterizer.
// No separate rasterizer, grid coordinator, guide preparation or copied DSP policy.
class TimeGraphicSource final {
public:
    static constexpr float authoringPhaseMaximum = 1.9999f;

    enum class Status { Ready, Empty, MissingMesh, SourceUnavailable, GuidesUnavailable };

    struct Publication {
        Rasterization::SnapshotView snapshot;
        Status status { Status::Empty };
        int layer { -1 };
        int primaryAxis {};
        bool active {};
        bool drawScales {};
    };

    struct Counts {
        std::uint64_t guideChecks {};
        std::uint64_t crossSections {};
    };

    explicit TimeGraphicSource(SingletonRepo& repo);

    bool isCurrentActive() const;
    bool envelopeAffectsCrossSection(int group) const;
    bool guideAffectsCrossSection() const;

    // Original WaveformInter2D configure-only startup, with no binding or seeding.
    GraphicRasterizer* configure();
    GraphicRasterizer* bindMesh(Mesh* mesh);
    GraphicRasterizer* bindCurrent();
    // Original source chooser preview/replacement: effective binding and render
    // with existing graphical morph/seed, without a pull or selection listener.
    GraphicRasterizer* updateEffectiveBinding();
    // C1's existing unchecked binding/seed step. Its original update remains with
    // the caller; strict native preparation admits before invoking the same step.
    GraphicRasterizer* bindSelectedAndSeed();
    // The existing C1 graph calls the same rasterizer update/listener primitive.
    void setParameterDetail(bool reduced);
    // Live display fact; restoring detail does not republish canonical columns.
    bool parameterDetailReduced() const;

    // Authoritative source/guide admission without rendering. Hosts may cache its
    // status at load/selection/guide boundaries for synchronous authoring eligibility.
    Publication inspectCurrent();

    // Current morph/Scratch/axis, retaining the established seed. DrawWave still
    // displays the authored synth curve in C1; only its processed sample overlay differs.
    Publication prepareCrossSection();
    Publication prepareEffectiveBinding();
    Publication prepareLayerSelectionAndEffectiveBinding();
    Publication preparePrimaryPosition(float acceptedProgress);
    // The canonical provider has applied the seed captured at the primary event.
    // Resolve current morph/Scratch without snapping or reseeding any role.
    Publication preparePrimaryPositionWithEstablishedSeeds(float acceptedProgress);

    // Original Waveform3D selection: bind durable current mesh, set the layer seed,
    // then update with the existing morph state. This is not a primary-position intent.
    Publication prepareLayerSelection();
    // A coalesced later content/off-axis refresh retains the selected-layer seed,
    // then binds the effective source and pulls/snaps morph before one raw update.
    Publication prepareLayerSelectionAndRefresh();

    // Render the coordinator's established morph/seed after checked binding and
    // source/Guide admission. No bind, morph pull, snap or seed changes.
    Publication prepareEstablishedState(const MeshLibrary::LayerTarget& target, const Mesh* expected);

    // Admitted coordinate edit on the existing selected role. Retains its binding,
    // morph and seed; no second admission scan or cross-section pull.
    Publication prepareBoundEdit(const Mesh* expected);

    // O(1) read after C1's original lifecycle. No admission, binding or preparation.
    Publication preparedCurrent() const;
    // O(1) storage/rasterizer certification before borrowing settled topology.
    bool isPreparedBinding(const MeshLibrary::LayerTarget& target, const Mesh* expected) const;
    const Counts& counts() const { return work; }

private:
    enum class Intent { CrossSection, PrimaryPosition, LayerSelection, EstablishedPrimaryPosition, LayerSelectionRefresh,
                        EffectiveBinding, LayerSelectionEffectiveBinding };

    Publication prepare(Intent intent, std::optional<float> primaryProgress = {});
    void updateSelected(Intent intent, GraphicRasterizer& selected);
    void updateEstablished(Publication& publication);
    Publication metadata(Mesh* mesh) const;
    Status admit(Mesh* mesh, int layer);
    GraphicRasterizer& rasterizer() const;
    void capture(Publication& publication) const;

    Counts work;
    SingletonRepo& repo;
};
