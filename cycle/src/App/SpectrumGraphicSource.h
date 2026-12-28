#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include <App/MeshLibrary.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>

class GraphicRasterizer;
class Mesh;
class SingletonRepo;

// Selected authored Spect/Phase cross-section, not the combined processed FFT column.
// Borrows the repository's graphical services on the serialized control path.
class SpectrumGraphicSource final {
public:
    enum class Status { Ready, Empty, MissingMesh, SourceUnavailable, GuidesUnavailable, UnsupportedDrawWave };

    struct Publication {
        // Owns numeric storage. Legacy topology links in SnapshotView are not frontend inputs.
        Rasterization::SnapshotView snapshot;
        MeshLibrary::LayerTarget target;
        Status status { Status::Empty };
        int group { -1 };
        int layer { -1 };
        int mode {};
        int primaryAxis {};
        int midiKey {};
        int phaseScale {};
        int amplitudeTension {};
        float frequencyMinimum {};
        float frequencyMaximum { 1.f };
        float range {};
        bool magnitude {};
        bool active {};
        bool bipolar {};
        bool drawScales {};
    };

    struct Counts {
        std::uint64_t guideChecks {};
        std::uint64_t crossSections {};
        std::uint64_t selectionReleases {};
        std::uint64_t audioEnablementRefreshes {};
    };

    struct DisplayModeResult {
        bool changed {};
        GraphicRasterizer* rasterizer {};
        explicit operator bool() const { return changed; }
    };

    explicit SpectrumGraphicSource(SingletonRepo& repo);

    int currentGroup() const;
    bool isCurrentActive() const;
    static bool curveIsBipolar(bool magnitude, int spectralMode);
    // Original Spectrum2D display rule, distinct from VisualDsp::columnIndex.
    // Normalized progress truncates progress * (count - 1); an empty product selects nothing.
    static int displayedColumnIndex(float progress, std::size_t count);

    // C1 dependency eligibility from the library's restoration/membership index and
    // shared refresh plan. No mesh traversal, index rebuilding or preparation.
    bool envelopeAffectsCrossSection(int group) const;
    bool guideAffectsCrossSection() const;

    // Original SpectrumInter2D startup: configure BOTH dimensions, return Spect,
    // without binding a mesh, pulling morph positions or preparing anything.
    GraphicRasterizer* configure();
    GraphicRasterizer* bindCurrent();
    GraphicRasterizer* bindMesh(int group, Mesh* mesh);
    GraphicRasterizer* bindEffective(int group);
    // Source chooser binding/render only; no morph pull, snap or reseeding.
    GraphicRasterizer* updateEffectiveBinding(int group);
    // Original Spectrum3D selection callback: bind/update only, preserving the
    // existing graphical morph and seed. No publication or admission side effects.
    GraphicRasterizer* updateLayerSelection();
    // Original SpectDelegate detail dispatch for the supplied source domain.
    void setParameterDetail(int group, bool reduced);

    // Original Spectrum3D domain command. No preset/history/audio mutation or
    // rasterization. Force retains C1's initial/restore rebind when mode is equal.
    // The borrowed rasterizer is for immediate C1 toolkit rebinding, never publication.
    DisplayModeResult selectDisplayMode(bool magnitude, bool force = false);

    // Source -> calculation -> guides; validate only the selected effective mesh.
    // Uses existing graphic morph/scratch/axis/scaling/seed state. No tables, source
    // grids, playback smoothing, mesh copies or processed stages are prepared.
    // Reprepare for selected mesh/mode/document, off-axis and guide/Scratch refreshes.
    // Primary-coordinate intents use preparePrimaryPosition. Processed bars independently
    // select their already-prepared column.
    Publication prepareCrossSection();
    Publication prepareEffectiveBinding();

    // An actual playback/primary-coordinate intent, after canonical morph/Scratch
    // settlement. Progress must match the accepted document coordinate at the float
    // boundary; otherwise returns SourceUnavailable without preparing. The original
    // playback operation seeds from the resolved Time target, NOT progress itself.
    // All three roles retain playback seed facts; only the selected cross-section renders.
    // Initial/document, off-axis, source/mode and guide refreshes use prepareCrossSection
    // and retain their existing seed instead of inventing a primary-position intent.
    Publication preparePrimaryPosition(float acceptedProgress);
    // The canonical provider has applied semantic-event seeds. Current morph is
    // resolved without snapping; this operation never reseeds this or peer roles.
    Publication preparePrimaryPositionWithEstablishedSeeds(float acceptedProgress);
    // Selected-layer callback, with owning publication and source/guide admission.
    // Unlike a content refresh, it never pulls or snaps the graphical morph.
    Publication prepareLayerSelection();
    // Consume established morph/seed after current display-binding and source/Guide
    // admission. Effective chooser previews remain valid; this is not an edit binding.
    Publication prepareEstablishedState(const MeshLibrary::LayerTarget& target, const Mesh* expected);
    // Existing selected-role update after an admitted inspector edit. Retains
    // binding, graphical morph and seed; no admission scan or canonical work.
    Publication prepareBoundEdit(const MeshLibrary::LayerTarget& target, const Mesh* expected);

    // Original physical selection-up phase. The caller retains live storage;
    // quiet capture retirement deliberately does not call this hook.
    void completeSelectionRelease(const Mesh& mesh);

    // O(1) C1 read after its existing binding/update lifecycle. No guide validation,
    // binding or preparation. Retain owning samples through later updates/restores.
    Publication preparedCurrent() const;
    // O(1) serialized source check before borrowing a prepared topology link.
    // Effective chooser candidates are valid display sources, independent of editing admission.
    bool isPreparedBinding(const MeshLibrary::LayerTarget& target, const Mesh* expected) const;
    // Checked captured Spect/Phase role, including hidden-role replay. The live
    // authoring owner separately requires this target to match the UI domain.
    bool isBoundTo(const MeshLibrary::LayerTarget& target, const Mesh* expected) const;
    const Counts& counts() const { return work; }

private:
    enum class Intent { CrossSection, PrimaryPosition, EstablishedPrimaryPosition, LayerSelection, EffectiveBinding };

    Publication prepare(Intent intent, std::optional<float> primaryProgress = {});
    Status admit(const Publication& publication, Mesh& mesh);
    void updateSelected(Intent intent, GraphicRasterizer& rasterizer, int group);
    void updateEstablished(Publication& publication);
    void preparePrimaryCrossSection(int group);
    GraphicRasterizer& rasterizerFor(int group) const;
    Publication metadata(Mesh* mesh, int group) const;
    void capture(Publication& publication) const;

    Counts work;
    SingletonRepo& repo;
};
