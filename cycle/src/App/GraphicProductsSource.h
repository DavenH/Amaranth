#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <App/MeshLibrary.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>

#include "../Updating/DynamicDetailUpdater.h"
#include "../Updating/GraphicPreparationObservation.h"

class Column;
class CycleMorphDocument;
class GraphicRefreshPlan;
class GuideCurveRuntime;
class Settings;
class SingletonRepo;
class SynthAudioSource;
class VisualDsp;

// Serialized control-thread preparation over the one repository-owned graphic engine.
// No frontend, topology or borrowed sample storage enters the published product.
class GraphicProductsSource final {
public:
    enum class Status { Ready, Empty, SourceUnavailable, GuidesUnavailable, UnsupportedDrawWave };
    enum class Refresh { All, Unison, Oscillator, Spectrum, Effects };
    // Distinguish original SourceScratch dependency work from SourceEnvelope3D.
    enum class EnvelopeOrigin { LayerDependency, Delegate };

    // Collect facts without collapsing refresh kinds: their coverage depends on ViewStage.
    struct Request {
        void add(Refresh kind);
        // Require the authored morph/envelope inputs even when canonical columns are empty.
        void requireAuthoredInputs();
        void addEnvelope(int group);
        void addEnvelope(const MeshLibrary::LayerTarget& target,
                         EnvelopeOrigin origin = EnvelopeOrigin::LayerDependency);
        void addGuide() { guide = true; }
        void addGuide(int channel);
        void removeGuideChannel(int removedIndex);
        // Original SourceIrModeller: raw first, then FX only at PostFX.
        // Coalesced commands retain only their latest durable target.
        void addIrSource(const MeshLibrary::LayerTarget& target);
        void addIrDetail(const MeshLibrary::LayerTarget& target, bool reduced);
        void selectDisplayMode() { displayMode = true; }
        bool empty() const;
        // Pending input facts only; guide/invalid envelope requests are conservative.
        // No dependency lookup, preparation, validation or counter changes.
        bool changesScratchInputs() const;

    private:
        friend class GraphicProductsSource;

        struct EnvelopeTarget {
            MeshLibrary::LayerTarget target;
            EnvelopeOrigin origin;
        };

        struct IrDetail {
            MeshLibrary::LayerTarget target;
            bool reduced;
        };

        bool preparationEmpty() const;

        std::array<bool, 5> refreshes {};
        std::array<bool, 3> envelopes {};
        std::vector<EnvelopeTarget> envelopeTargets;
        std::vector<int> guideChannels;
        std::optional<MeshLibrary::LayerTarget> irSource;
        std::optional<IrDetail> irDetail;
        bool guide {};
        bool invalidEnvelope {};
        bool displayMode {};
        bool authoredInputsRequired {};
    };

    struct Record {
        std::size_t offset {};
        int count {};
        float x {};
        int midiKey {};
    };

    struct NumericColumns {
        // Exact packed rows, including ragged Red-axis lengths; never resampled.
        std::vector<float> samples;
        std::vector<Record> records;
        int stage {};
    };

    struct Columns : NumericColumns {
        bool magnitude {};
        int phaseScale {};
    };

    struct TimeColumns : NumericColumns {
        bool detailReduced {};
    };

    struct Publication {
        Status status { Status::Empty };
        // Frequency and selected-stage Time are captured in the same completed round.
        std::shared_ptr<const Columns> columns;
        std::shared_ptr<const TimeColumns> timeColumns;
    };

    struct IrRawReceipt {
        MeshLibrary::LayerTarget target;
        std::uint64_t revision {};
        Rasterization::SnapshotView raw;
    };

    struct Preparation {
        Publication publication;
        // This drain's accepted raw work, independent of canonical availability.
        std::optional<IrRawReceipt> irRaw;
    };

    struct Counts {
        std::uint64_t envelopeGrids {};
        // Volume, Pitch, Scratch, indexed by their original group identifiers.
        std::array<std::uint64_t, 3> envelopes {};
        std::uint64_t oscillatorValidations {};
        std::uint64_t scratchDependencyQueries {};
        std::uint64_t guideDependencyQueries {};
        // Time, magnitude, phase. Count admission scans separately from numerical stages.
        std::array<std::uint64_t, 3> sourceLayerVisits {};
        std::array<std::uint64_t, 3> sourceGeometryValidations {};
        // Original VisualDsp stage order: Time, Envelope, FFT, FX.
        std::array<std::uint64_t, 4> stages {};
        std::uint64_t irRawStages {};
        std::uint64_t dependencyMeshes {};
        std::uint64_t publications {};
        std::uint64_t copiedSamples {}; // Existing frequency-copy count.
        std::uint64_t timeCopiedSamples {};
    };

    explicit GraphicProductsSource(SingletonRepo& repo);
    GraphicProductsSource(const GraphicProductsSource&) = delete;
    GraphicProductsSource& operator=(const GraphicProductsSource&) = delete;

    // Width is the original Waveform3D drawable width, never the spectrum viewport width.
    // All restores every graphical envelope before Time -> Envelope -> FFT -> FX.
    // Unison starts at Time; oscillator controls start at Envelope; effects start at FX.
    // Spectrum starts at Envelope, or FFT before PostEnvelopes, and never rerenders Time.
    // Partials reuse certified upstream grids and validate only geometry they render.
    // Hosts route Time/off-axis morph changes as All and collect every other intent.
    // A missing/incompatible upstream product promotes a partial request to All.
    // Locks source -> calculation -> guides through validation/preparation/owning capture;
    // deliver frontend notifications only after this returns. No guide tables are prepared.
    // This is the authoritative merge/admission/preparation/publication boundary.
    // An empty request retains the current product without any preparation.
    // A display-only intent selects/captures an already-prepared frequency matrix:
    // no DSP, admission or guides; Time retains identity. Alternative modes are
    // cached lazily until actual preparation invalidates them. A debounced resize
    // retains its last prepared matrix until that independent preparation runs.
    Publication prepare(int originalWaveformDrawableWidth, const Request& request);
    Publication prepare(int originalWaveformDrawableWidth, Refresh kind = Refresh::All);
    Preparation prepareRound(int originalWaveformDrawableWidth, const Request& request,
                             const GraphicPreparationObservation::Handle& observation = {});
    // A replaced document cannot retain its predecessor's transient FX detail.
    // State only: no old-target raw notification or numeric preparation.
    void resetDocumentDetail();

    // Original EnvelopeDelegate/SourceScratch refresh, not group navigation or metadata.
    // Volume/Pitch reuse Time and validate only the changed envelope. Scratch reads the
    // library's prepared dependency index to choose Time, Envelope or no downstream work.
    // Membership commands explicitly requesting SourceMorph still use prepare(All).
    Publication prepareEnvelope(int originalWaveformDrawableWidth, int group);

    // Original SourceGuideCurve routing for the selected guide. The guide owner must
    // publish prepared resources before notifying its mutation; this reader checks
    // readiness but never prepares tables or rebuilds dependency indexes. ScratchUpdate
    // and the current EnvelopeDelegate run before one consolidated downstream chain.
    Publication prepareGuide(int originalWaveformDrawableWidth);

    // O(1), no validation, traversal, sample copies or numerical preparation. Use for
    // viewport navigation and movement along the already-prepared primary morph axis.
    const Publication& publication() const { return current; }
    const Counts& counts() const { return work; }
    // Actual completed restoreInputs work, independently of canonical availability.
    std::uint64_t authoredInputPreparationRevision() const { return work.envelopeGrids; }
    // Completed Guide-dependent raw Envelope preparation, excluding other refreshes.
    std::uint64_t guideEnvelopePreparationRevision(int group) const;

private:
    struct PreparationPlan {
        void includeStage(int stage, bool admitRuntime = false);

        std::array<bool, 3> envelopes {};
        std::array<bool, 3> guideEnvelopes {};
        int firstStage { -1 };
        int currentEnvelope { -1 };
        bool all {};
        // Envelope-only C1 commands reuse source admission; runtime intents admit their merged chain.
        bool validateStages {};
        bool scratchUpdate {};
        std::vector<int> requiredGuides;
    };

    PreparationPlan planPreparation(const Request& request, int width, int viewStage);
    void includeEnvelope(PreparationPlan& plan, const Request::EnvelopeTarget& envelope,
                         std::vector<int>& scratchChannels);
    void includeGuide(PreparationPlan& plan, int viewStage, int channel);
    Status validatePreparation(const PreparationPlan& plan, int viewStage);
    Status validateLayer(int group, int index);
    Status validateOscillatorGroup(int group);
    Status validateEnvelope(int group);
    Status validateEnvelopes();
    Status validateEffects(int viewStage);
    Status validateInputs(int firstStage, int viewStage, bool allEnvelopes);

    bool upstreamMatches(int width, int viewStage) const;
    void bindEnvelope(int group);
    void restoreInputs(int width, const GraphicPreparationObservation::Handle& observation);
    void rasterizeEnvelope(int group, int width);
    void pullScratchPositions();
    void rasterizeEnvelopes(const PreparationPlan& plan, int width,
                            const GraphicPreparationObservation::Handle& observation);
    static int firstStage(Refresh kind, int viewStage);
    static int firstDependencyStage(const GraphicRefreshPlan& plan);

    void prepareStages(int width, int viewStage, int firstStage,
                       const GraphicPreparationObservation::Handle& observation);
    Publication prepareCanonical(int width, const Request& request,
                                 const GraphicPreparationObservation::Handle& observation);

    static void copyColumns(NumericColumns& product, const std::vector<Column>& columns, int viewStage);
    std::shared_ptr<const Columns> captureFrequency(int viewStage,
            const GraphicPreparationObservation::Handle& observation = {});
    std::shared_ptr<const TimeColumns> captureTime(int viewStage,
            const GraphicPreparationObservation::Handle& observation);
    Publication capture(int viewStage, const GraphicPreparationObservation::Handle& observation);
    Publication selectDisplayMode(const GraphicPreparationObservation::Handle& observation);
    Publication unavailable(Status status);

    int preparedWidth {};
    int preparedAxis {};
    int preparedStage {};
    std::uint64_t preparedGeneration {};
    Counts work;
    std::array<std::uint64_t, 3> guideEnvelopeRevisions {};
    Publication current;
    std::array<std::shared_ptr<const Columns>, 2> frequencyModes;
    DynamicDetailUpdateable effectsDetail;

    SingletonRepo& repo;
    VisualDsp& visual;
    MeshLibrary& library;
    GuideCurveRuntime& guides;
    CycleMorphDocument& morph;
    Settings& settings;
    SynthAudioSource& source;
};
