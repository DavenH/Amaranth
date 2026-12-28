#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <utility>

#include <App/AppConstants.h>
#include <App/AuthoringToolState.h>
#include <App/CycleAudioPlayback.h>
#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/CycleMorphDocument.h>
#include <App/CycleOscillatorDocument.h>
#include <App/CyclePresetAdmission.h>
#include <App/GuideCurveGraphicSource.h>
#include <App/GuideLayerMembership.h>
#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <App/Settings.h>
#include <App/SourceLayerMembership.h>
#include <App/SpectrumGraphicSource.h>
#include <App/TimeGraphicSource.h>
#include <App/UnisonEditorState.h>
#include <Audio/AudioHub.h>
#include <Audio/Effects/Delay.h>
#include <Audio/Effects/Equalizer.h>
#include <Audio/Effects/IrModeller.h>
#include <Audio/Effects/Reverb.h>
#include <Audio/Effects/Unison.h>
#include <Audio/Effects/WaveShaper.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/ModulationService.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/Mesh.h>
#include <Util/CommonEnums.h>

#include "AmplitudeEdits.h"
#include "EnvelopePointSelection.h"
#include "GuidePointEditor.h"
#include "TimePointEditor.h"
#include "SurfaceAuthoring.h"
#include "EnvelopeSurfaceAuthoring.h"
#include "SpectrumPointSelection.h"
#include "WaveshaperAuthoring.h"
#include "IrModellerAuthoring.h"
#include "VertexPropertiesEditor.h"
#include "VertexInspector.h"
#include "EngineParameterModels.h"
#include "MorphDragState.h"
#include "ParameterEdits.h"
#include "PresetSession.h"
#include "PresetSessionPublication.h"
#include "SessionHistory.h"
#include "SourceLayerParameterEdits.h"

namespace CycleQt {

class PresetSession::Impl final :
        public Document::Listener
    ,   public CycleMorphDocument::Listener
    ,   public MeshLibrary::Listener {
public:
    struct IdentityState {
        Impl* owner {};
    };

    using Mutation = PresetSessionPublication::Scope;

    explicit Impl(CycleEngineBootstrap& engine);
    ~Impl() override;
    bool open(const std::string& path);
    bool selectLayer(int index);
    bool selectVertex(int index);
    bool changeSourceLayerMembership(const MeshLibrary::LayerTarget& target, bool adding);
    void clearSelection();
    void setCoordinate(int dimension, double value, bool live = false);
    void setMorph(float time, float red, float blue);
    bool cancelEdit();
    bool replay(bool forward);
    bool fail(std::string message);
    void changed(unsigned changes, bool invalidateWaveform = false);
    void sourceLayerParametersChanged(const SourceLayerParameterEdits::Change& change);
    void prepareGuideLevels(const GuideCurveLevelState::Target& target);
    void oscillatorLayerChanged(const OscillatorLayerState::Target& target,
                                OscillatorLayerState::Edit edit, bool valueChanged);
    void vertexChanged(const MeshLibrary::LayerTarget& target, bool prepared,
                       bool globalRefresh, SourceLayerRefresh::Graphics route,
                       const std::shared_ptr<const void>& preparedProduct = {});
    bool retireGuideInput(const MeshLibrary::LayerTarget& target);

    int selectedLayer() const;
    int selectedVertex() const;
    void refreshAuthoringEligibility();
    void reconcileDocument();
    void reconcileSourceMembership(const SourceLayerMembership::Result& result);
    bool retireSourceEdits(int group);
    bool finishEnvelopeInput(const SessionHistory::Operation& operation);
    bool finishEditsForSave();
    CyclePresetFileCommands::Result savePreset(const CyclePresetFileCommands::Context& context,
            const std::function<CyclePresetFileCommands::Result()>& write);
    SourceMeshCommands::Result editSourceMesh(SourceMeshCommands& commands, SourceMeshCommands::Token token, bool doubling);
    GuideMeshChooserSession::Result editGuideMesh(const std::function<GuideMeshChooserSession::Result(
            const GuideMeshChooserSession::Before&, const GuideMeshChooserSession::Prepared&)>& edit);
    EnvelopeMeshChooserSession::Result editEnvelopeMesh(const std::function<EnvelopeMeshChooserSession::Result(
            const EnvelopeMeshChooserSession::Before&, const EnvelopeMeshChooserSession::Prepared&)>& edit);

    void documentAboutToLoad() override;
    void documentHasLoaded() override;
    void morphChanged(const CycleMorphDocument::Change& change) override;
    void layerChanged(int group, int index) override;
    void effectiveMeshChanged(int group, Mesh* mesh, MeshLibrary::ChangeCause cause) override;

    CycleEngineBootstrap& engine;
    SingletonRepo& repo;
    Document& document;
    CycleAudioPlayback& playback;
    MeshLibrary& library;
    CycleMorphDocument& morph;
    GuideCurveRuntime& guides;
    UnisonEditorState unisonEditor;
    std::unique_ptr<CycleMorphDocument::Subscription> morphSubscription;
    std::unique_ptr<MeshLibrary::ListenerSubscription> layerSubscription;
    PresetSessionPublication publication;
    // Domain callbacks retain checked identity, never ownership of this session.
    std::shared_ptr<IdentityState> identity { std::make_shared<IdentityState>() };
    TimeAuthoringState authoring;
    CycleMorphDocument::Snapshot observedMorph;
    MorphDragState morphDrag;
    std::array<uint64_t, 3> sourceMembershipSequences {};
    std::string title;
    OperationCounts counts;
    SessionHistory history;
    AmplitudeEdits edits;
    VertexInspector inspector;
    GuidePointEditor guidePoints;
    TimePointEditor timePoints;
    EnvelopePointSelection envelopePoints;
    SpectrumPointSelection spectrumPoints;
    WaveshaperAuthoring waveshaper;
    IrModellerAuthoring irAuthoring;
    SurfaceAuthoring surfaces;
    EnvelopeSurfaceAuthoring envelopeSurface;
    ParameterEdits delayEdits;
    ParameterEdits reverbEdits;
    ParameterEdits equalizerEdits;
    ParameterEdits waveshaperEdits;
    ParameterEdits irModellerEdits;
    ParameterEdits oscillatorEdits;
    ParameterEdits utilityEdits;
    SourceLayerParameterEdits timeLayerParameters;
    SourceLayerParameterEdits spectrumLayerParameters;
    std::size_t loadReads {};
    uint64_t loadGuidePreparations {};
    uint64_t loadGuideMeshes {};
};

PresetSession::Impl::Impl(CycleEngineBootstrap& engine) :
        engine                  (engine)
    ,   repo                    (engine.repository())
    ,   document                (repo.get<Document>("Document"))
    ,   playback                (engine.audioPlayback())
    ,   library                 (repo.get<MeshLibrary>("MeshLibrary"))
    ,   morph                   (engine.morphDocument())
    ,   guides                  (engine.guideRuntime())
    ,   unisonEditor            (engine.audioSource().getUnison())
    ,   authoring               (repo)
    ,   observedMorph           (morph.snapshot())
    ,   morphDrag               (engine, [lifetime = identity] {
            if (auto* owner = lifetime->owner) {
                owner->publication.morphGestureChanged();
            }
        })
    ,   history                 (publication.historyScopeFactory())
    ,   edits                   (history)
    ,   inspector               (repo, history, [lifetime = identity](const auto& change) {
            if (auto* owner = lifetime->owner) {
                const Mutation mutation(owner->publication);
                owner->vertexChanged(change.target, change.prepared, change.globalRefresh, change.graphics);
                owner->surfaces.selectionChanged(change.target);
                owner->publication.vertexInspectorChanged();
            }
        }, [lifetime = identity](const auto& change) {
            if (auto* owner = lifetime->owner) {
                const Mutation mutation(owner->publication);
                owner->vertexChanged(change.target, change.prepared, change.globalRefresh, change.graphics,
                                     change.preparedProduct);
                owner->publication.vertexInspectorChanged();
            }
        })
    ,   guidePoints             (repo, history, engine.constructGuideGraphicSource(), [this](const auto& change) {
            vertexChanged(change.target, change.prepared, change.globalRefresh, SourceLayerRefresh::Graphics::Target);
        })
    ,   timePoints             (repo, history, [this](const auto& change) {
            vertexChanged(change.target, change.prepared, change.globalRefresh, SourceLayerRefresh::Graphics::Global);
        }, [this](const MeshLibrary::LayerTarget& target, int index) {
            const Mutation mutation(publication);
            authoring.rememberVertex(target, index);
            surfaces.selectionChanged(target);
            changed(SelectionChanged | EditStateChanged | StateChanged);
        }, [this](const auto& binding) {
            surfaces.beforeTopology(binding.target);
        }, [this](const auto& binding, const auto& cubes, const auto& vertices) {
            surfaces.detaching(binding.target, cubes, vertices);
        })
    ,   envelopePoints          (repo, history, [lifetime = identity](const auto& change) {
            if (auto* owner = lifetime->owner) {
                const Mutation mutation(owner->publication);
                owner->vertexChanged(change.target, change.prepared, change.globalRefresh,
                                     SourceLayerRefresh::Graphics::Target);
                if (change.selectionChanged) {
                    owner->changed(SelectionChanged | StateChanged);
                }
            }
        }, [lifetime = identity](const MeshLibrary::LayerTarget& target) {
            auto* owner = lifetime->owner;
            if (owner == nullptr || !owner->library.isCurrentLayerTarget(target)) {
                return false;
            }
            owner->history.markModified();
            return true;
        }, [lifetime = identity](const auto& binding, bool) {
            auto* owner = lifetime->owner;
            const bool accepted = owner != nullptr
                    && owner->envelopeSurface.beforeTopology(binding.target, binding.mesh);
            return MeshPointMembership::Preparation { accepted, true };
        }, [lifetime = identity](const auto& binding, const auto& cubes, const auto& vertices) {
            if (auto* owner = lifetime->owner) {
                owner->envelopeSurface.detaching(binding.target, cubes, vertices);
            }
        })
    ,   spectrumPoints          (repo, history, [lifetime = identity](const auto& change) {
            if (auto* owner = lifetime->owner) {
                const Mutation mutation(owner->publication);
                owner->vertexChanged(change.target, change.prepared, change.globalRefresh,
                                     SourceLayerRefresh::Graphics::Target);
                if (change.selectionChanged) {
                    owner->surfaces.selectionChanged(change.target);
                    owner->changed(SelectionChanged | StateChanged);
                }
            }
        }, [lifetime = identity] {
            return lifetime->owner != nullptr
                    && lifetime->owner->surfaces.prepareCurveOpposite(SurfaceAuthoring::Panel::Spectrum);
        }, [lifetime = identity](const auto& binding) {
            if (auto* owner = lifetime->owner) {
                owner->surfaces.beforeTopology(binding.target);
            }
        }, [lifetime = identity](const auto& binding, const auto& cubes, const auto& vertices) {
            if (auto* owner = lifetime->owner) {
                owner->surfaces.detaching(binding.target, cubes, vertices);
            }
        })
    ,   waveshaper              (repo, history, inspector, publication)
    ,   irAuthoring             (repo, history, inspector, publication)
    ,   surfaces                (repo, history, timePoints, spectrumPoints, [this](unsigned repaints) {
            publication.surfaceAuthoringChanged(repaints);
        }, [this] {
            const Mutation mutation(publication);
            publication.vertexInspectorChanged();
            changed(SelectionChanged | EditStateChanged);
        }, [this](const auto& target, bool prepared, bool canonical, auto route) {
            vertexChanged(target, prepared, canonical, route);
        })
    ,   envelopeSurface         (repo, history, [lifetime = identity] {
            if (auto* owner = lifetime->owner) {
                owner->publication.envelopeSurfaceChanged();
            }
        }, [lifetime = identity] {
            if (auto* owner = lifetime->owner) {
                const Mutation mutation(owner->publication);
                owner->publication.vertexInspectorChanged();
                owner->changed(SelectionChanged | EditStateChanged);
            }
        }, [lifetime = identity](const auto& target, bool prepared, bool canonical, auto route,
                                 const std::shared_ptr<const void>& preparedProduct) {
            if (auto* owner = lifetime->owner) {
                owner->vertexChanged(target, prepared, canonical, route, preparedProduct);
            }
        }, [lifetime = identity] {
            if (auto* owner = lifetime->owner) {
                owner->envelopePoints.synchronizeImplicitValue();
            }
        }, { [lifetime = identity](const auto& binding, bool) {
            auto* owner = lifetime->owner;
            const bool accepted = owner != nullptr && owner->envelopePoints.beginExternalTopology(binding);
            return MeshPointMembership::Preparation { accepted, true };
        }, [lifetime = identity](const auto& binding) {
            if (auto* owner = lifetime->owner) {
                owner->envelopePoints.externalTopologyStored(binding);
            }
        }, [lifetime = identity](const auto& binding, const auto& cubes, const auto&) {
            if (auto* owner = lifetime->owner) {
                owner->envelopePoints.retireExternalCubes(binding, cubes);
            }
        }, {} })
    ,   delayEdits              (history, EngineParameterModels::directEffectParameters(
                engine.audioSource().getDelay().parameters(), engine.audioSource().getLock()), [this] {
            changed(DelayChanged | EditStateChanged | StateChanged);
        })
    ,   reverbEdits             (history, EngineParameterModels::directEffectParameters(
                engine.audioSource().getReverb().parameters(), engine.audioSource().getLock()), [this] {
            changed(ReverbChanged | EditStateChanged | StateChanged);
        })
    ,   equalizerEdits          (history, EngineParameterModels::directEffectParameters(
                engine.audioSource().getEqualizer().parameters(), engine.audioSource().getLock()), [this] {
            changed(EqualizerChanged | EditStateChanged | StateChanged);
        })
    ,   waveshaperEdits         (history, EngineParameterModels::waveshaperParameters(
                engine.audioSource().getWaveshaper().parameters(), engine.audioSource().getLock()), [this] {
            changed(WaveshaperChanged | EditStateChanged | StateChanged);
        })
    ,   irModellerEdits         (history, EngineParameterModels::irModellerParameters(
                engine.audioSource().getIrModeller().parameters(), engine.audioSource().getLock()), [this] {
            changed(IrModellerChanged | EditStateChanged | StateChanged);
        })
    ,   oscillatorEdits         (history, EngineParameterModels::oscillatorParameters(
                repo.get<CycleOscillatorDocument>("CycleOscillatorDocument"), engine.audioSource()), [this] {
            changed(OscillatorChanged | EditStateChanged | StateChanged);
        })
    ,   utilityEdits            (history, EngineParameterModels::utilityParameters(
                repo.get<ModulationService>("ModulationService")), [this] {
            changed(ModulationChanged | EditStateChanged | StateChanged);
        })
    ,   timeLayerParameters     (history, engine, false, [this](const auto& change) { sourceLayerParametersChanged(change); })
    ,   spectrumLayerParameters (history, engine, true, [this](const auto& change) { sourceLayerParametersChanged(change); }) {
    if (!playback.canReplacePreset()) {
        throw std::invalid_argument("Native preset sessions cannot use another audio processor");
    }
    identity->owner = this;
    guidePoints.setScalarObserver(inspector.observer());
    timePoints.setScalarObserver(inspector.observer());
    envelopePoints.setScalarObserver(inspector.observer());
    spectrumPoints.setScalarObserver(inspector.observer());
    surfaces.observe(inspector.observer());
    envelopeSurface.observe(inspector.observer());
    reconcileDocument();
    refreshAuthoringEligibility();
    morphSubscription = morph.subscribe(*this);
    layerSubscription = library.subscribe(*this);
    document.addListener(this);
}

PresetSession::Impl::~Impl() {
    identity->owner = nullptr;
    publication.retire();
    morphDrag.retire();
    document.removeListener(this);
    morphSubscription.reset();
    layerSubscription.reset();
    history.clear();
}

void PresetSession::Impl::vertexChanged(const MeshLibrary::LayerTarget& target, bool prepared,
        bool globalRefresh, SourceLayerRefresh::Graphics route,
        const std::shared_ptr<const void>& preparedProduct) {
    publication.vertexChanged(target, prepared, globalRefresh, route, preparedProduct);
}

bool PresetSession::Impl::fail(std::string message) {
    return publication.fail(std::move(message));
}

void PresetSession::Impl::changed(unsigned changes, bool invalidateWaveform) {
    if ((changes & StateChanged) != 0) {
        const auto lifetime = identity;
        morphDrag.reconcile();
        if (lifetime->owner == nullptr) {
            return;
        }
    }
    publication.changed(changes | (invalidateWaveform ? TimeCurveInvalidated : 0u));
}

void PresetSession::Impl::sourceLayerParametersChanged(const SourceLayerParameterEdits::Change& change) {
    unsigned flags = EditStateChanged | StateChanged;
    if (change.target) {
        const int group = change.target->group;
        flags |= group == LayerGroups::GroupTime ? TimeLayerParameterChanged
                : group == LayerGroups::GroupSpect ? MagnitudeLayerParameterChanged : PhaseLayerParameterChanged;
        if (change.graphics) {
            flags |= group == LayerGroups::GroupTime ? TimeLayerParameterGraphicsChanged
                    : group == LayerGroups::GroupSpect ? MagnitudeLayerParameterGraphicsChanged : PhaseLayerParameterGraphicsChanged;
        }
    }
    changed(flags);
}

bool PresetSession::Impl::open(const std::string& path) {
    if (!playback.canReplacePreset()) {
        return fail("Cannot replace a preset while another audio processor is active.");
    }
    ++counts.fileReads;
    const auto reads = Mesh::getJsonReadCount();
    std::optional<PresetFileReader::DecodedPreset> input;
    CyclePresetAdmission::Result admission;
    try {
        const int magic = repo.get<AppConstants>("AppConstants").getAppConstant(Constants::DocMagicCode);
        input = PresetFileReader::readDetached(juce::String::fromUTF8(path.c_str()), document.getDetails(), magic);
        if (input.has_value()) {
            admission = CyclePresetAdmission::inspect(*input, library);
        }
    } catch (const std::exception& exception) {
        counts.meshLoads += Mesh::getJsonReadCount() - reads;
        return fail("Cannot open preset: " + std::string(exception.what()));
    }
    counts.meshLoads += Mesh::getJsonReadCount() - reads;
    if (!input.has_value() || !admission.accepted) {
        return fail("Cannot open preset: " + (input.has_value() ? admission.error.toStdString() : path));
    }
    // Acceptance is complete. The document's about-to-load callback retires actions
    // while their targets still exist, including for other production load callers.
    return document.applyDecoded(std::move(*input));
}

int PresetSession::Impl::selectedLayer() const { return authoring.selectedLayer(); }
int PresetSession::Impl::selectedVertex() const { return authoring.selectedVertex(); }
void PresetSession::Impl::refreshAuthoringEligibility() { authoring.refreshEligibility(); }

void PresetSession::Impl::reconcileDocument() {
    title = document.getDocumentName().toStdString();
    authoring.reconcileDocument();
}

void PresetSession::Impl::documentAboutToLoad() {
    const auto lifetime = identity;
    publication.beginLoad();
    morphDrag.retire();
    surfaces.retire();
    envelopeSurface.retire();
    inspector.retire();
    guidePoints.retire(library.currentLayerTarget(LayerGroups::GroupGuideCurve));
    timePoints.retire();
    envelopePoints.retire();
    spectrumPoints.retire();
    waveshaper.retire();
    if (lifetime->owner == nullptr) {
        return;
    }
    irAuthoring.retire();
    if (lifetime->owner == nullptr) {
        return;
    }
    history.clear();
    if (lifetime->owner == nullptr) {
        return;
    }
    clearSelection();
    loadReads = Mesh::getJsonReadCount();
    loadGuidePreparations = guides.preparationCount();
    loadGuideMeshes = guides.waveformPreparationCount();
}

void PresetSession::Impl::documentHasLoaded() {
    const Mutation mutation(publication);
    const auto lifetime = identity;
    auto& audio = playback;
    const auto ticket = audio.currentLoad();
    if (!audio.beginPostLoad(ticket) || lifetime->owner == nullptr
            || !audio.prepareEffects(ticket) || lifetime->owner == nullptr
            || !audio.prepareSamples(ticket) || lifetime->owner == nullptr) {
        return;
    }
    counts.meshLoads += Mesh::getJsonReadCount() - loadReads;
    counts.guidePreparations += guides.preparationCount() - loadGuidePreparations;
    counts.guideMeshLoads += guides.waveformPreparationCount() - loadGuideMeshes;
    publication.clearError();
    reconcileDocument();
    refreshAuthoringEligibility();
    observedMorph = morph.snapshot();
    unisonEditor.reconcile();
    publication.endLoad();
    if (!audio.resumePrepared(ticket) || lifetime->owner == nullptr) {
        return;
    }
    changed(DocumentChanged | SelectionChanged | MorphChanged | EditStateChanged | StateChanged
            | DelayChanged | ReverbChanged | EqualizerChanged | UnisonChanged | OscillatorChanged
            | ModulationChanged | WaveshaperChanged | IrModellerChanged | GeometryChanged, true);
}

void PresetSession::Impl::morphChanged(const CycleMorphDocument::Change& change) {
    const Mutation mutation(publication);
    if (change.snapshot.generation < observedMorph.generation) {
        return;
    }
    const auto lifetime = identity;
    morphDrag.reconcile();
    if (lifetime->owner == nullptr) {
        return;
    }
    const auto operation = history.operation();
    if (change.snapshot.primaryAxis != observedMorph.primaryAxis) {
        if (!surfaces.finishInput() || !operation.valid()) {
            return;
        }
        if (!envelopeSurface.finishInput() || !operation.valid()) {
            return;
        }
        envelopeSurface.retireInput();
        const auto spectrumToken = spectrumPoints.product().pressedToken;
        if (spectrumToken != 0 && (!spectrumPoints.finishInput(spectrumToken) || !operation.valid())) {
            return;
        }
    }
    const bool coordinatesChanged = !std::equal(change.snapshot.values.begin(), change.snapshot.values.begin() + 3,
            observedMorph.values.begin());
    const bool modelChanged = change.snapshot.values != observedMorph.values
            || change.snapshot.viewDepth != observedMorph.viewDepth || change.snapshot.insertDepth != observedMorph.insertDepth
            || change.snapshot.primaryAxis != observedMorph.primaryAxis || change.snapshot.linking != observedMorph.linking
            || change.snapshot.rangeEnabled != observedMorph.rangeEnabled;
    observedMorph = change.snapshot;
    if (modelChanged) {
        changed(MorphChanged | StateChanged, coordinatesChanged);
    }
}

void PresetSession::Impl::layerChanged(int group, int index) {
    const Mutation mutation(publication);
    juce::ignoreUnused(index);
    if (!publication.loading() && group == LayerGroups::GroupGuideCurve) {
        refreshAuthoringEligibility();
    }
    if (!publication.loading() && group == LayerGroups::GroupTime) {
        refreshAuthoringEligibility();
        authoring.observeBinding();
        clearSelection();
        cancelEdit();
        changed(SelectionChanged | EditStateChanged | StateChanged, true);
    }
}

void PresetSession::Impl::effectiveMeshChanged(int group, Mesh* effectiveMesh, MeshLibrary::ChangeCause cause) {
    const Mutation mutation(publication);
    surfaces.effectiveMeshChanged(group, effectiveMesh);
    if (publication.loading() || cause == MeshLibrary::ChangeCause::Preview) {
        return;
    }
    if (group == LayerGroups::GroupGuideCurve) {
        refreshAuthoringEligibility();
    }
    if (group != LayerGroups::GroupTime) {
        return;
    }
    refreshAuthoringEligibility();
    if (authoring.observeBinding()) {
        clearSelection();
    }
}

bool PresetSession::Impl::selectLayer(int index) {
    if (!juce::isPositiveAndBelow(index, library.getLayerGroup(LayerGroups::GroupTime).size())) {
        return fail("Time-layer index is out of range.");
    }
    cancelEdit();
    publication.clearError();
    library.setCurrentIndex(LayerGroups::GroupTime, index);
    changed(SelectionChanged | EditStateChanged | StateChanged);
    return true;
}

bool PresetSession::Impl::selectVertex(int index) {
    if (!authoring.canSelectVertex(index)) {
        return fail("Authored vertex index is out of range.");
    }
    cancelEdit();
    authoring.selectVertex(index);
    publication.clearError();
    changed(SelectionChanged | EditStateChanged | StateChanged);
    return true;
}

void PresetSession::Impl::clearSelection() {
    if (authoring.clearSelection()) {
        changed(SelectionChanged | StateChanged);
    }
}

void PresetSession::Impl::setCoordinate(int dimension, double value, bool live) {
    if (!morph.setValue(dimension, value)) {
        fail("Morph coordinates must be finite.");
        return;
    }
    if (live) {
        morph.deliverLivePosition(dimension, static_cast<float>(morph.commandValue(dimension)));
        changed(StateChanged);
    }
    if (!publication.error().empty()) {
        publication.clearError();
        changed(StateChanged);
    }
}

void PresetSession::Impl::setMorph(float time, float red, float blue) {
    if (!std::isfinite(time) || !std::isfinite(red) || !std::isfinite(blue)) {
        fail("Morph coordinates must be finite.");
        return;
    }
    setCoordinate(Vertex::Time, time);
    setCoordinate(Vertex::Red, red);
    setCoordinate(Vertex::Blue, blue);
}

bool PresetSession::Impl::cancelEdit() {
    const auto writes = edits.operationCounts().writes;
    const bool ended = edits.cancel();
    if (ended) {
        const bool geometry = edits.operationCounts().writes != writes;
        changed(EditStateChanged | StateChanged | (geometry ? GeometryChanged : 0u), geometry);
    }
    return ended;
}

bool PresetSession::Impl::replay(bool forward) {
    const auto operation = history.operation();
    if (unisonEditor.editing()) {
        return false;
    }
    {
        const juce::ScopedLock gate(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
        if (!(forward ? history.redo() : history.undo())) {
            return false;
        }
    }
    guidePoints.prepareReplay();
    if (!operation.valid()) {
        return false;
    }
    timePoints.prepareReplay();
    if (!operation.valid()) {
        return false;
    }
    spectrumPoints.prepareReplay();
    if (!operation.valid()) {
        return false;
    }
    waveshaper.points().prepareReplay();
    if (!operation.valid()) {
        return false;
    }
    irAuthoring.points().prepareReplay();
    if (!operation.valid()) {
        return false;
    }
    surfaces.prepareReplay();
    if (!operation.valid()) {
        return false;
    }
    envelopePoints.prepareReplay();
    if (!operation.valid()) {
        return false;
    }
    envelopeSurface.prepareReplay();
    if (!operation.valid()) {
        return false;
    }
    const auto target = edits.takeReplayedTarget();
    if (target.has_value()) {
        library.setCurrentIndex(LayerGroups::GroupTime, target->layer);
        authoring.rememberReplayedVertex(target->layer, target->index);
    }
    changed(EditStateChanged | StateChanged | (target.has_value() ? SelectionChanged | GeometryChanged : 0u),
            target.has_value());
    return true;
}

PresetSession::PresetSession(CycleEngineBootstrap& engine) : impl(std::make_unique<Impl>(engine)) {
}

PresetSession::~PresetSession() = default;

std::unique_ptr<PresetSession::Subscription> PresetSession::subscribe(Listener& listener) {
    return impl->publication.subscribe(listener);
}

bool PresetSession::open(const std::string& path) {
    const Impl::Mutation mutation(impl->publication);
    return impl->open(path);
}

bool PresetSession::selectLayer(int index) {
    const Impl::Mutation mutation(impl->publication);
    return impl->selectLayer(index);
}

void PresetSession::setMorph(float time, float red, float blue) {
    const Impl::Mutation mutation(impl->publication);
    impl->setMorph(time, red, blue);
}

void PresetSession::setTime(double value) {
    const Impl::Mutation mutation(impl->publication);
    impl->setCoordinate(Vertex::Time, value);
}

void PresetSession::setRed(double value) {
    const Impl::Mutation mutation(impl->publication);
    impl->setCoordinate(Vertex::Red, value);
}

void PresetSession::setBlue(double value) {
    const Impl::Mutation mutation(impl->publication);
    impl->setCoordinate(Vertex::Blue, value, true);
}

bool PresetSession::acceptMorphControl(int dimension, double value) {
    const auto lifetime = impl->identity;
    const Impl::Mutation mutation(impl->publication);
    const bool accepted = impl->morph.acceptControlValue(dimension, value, impl->morphSubscription.get());
    if (auto* owner = lifetime->owner; accepted && owner != nullptr) {
        owner->publication.morphControlChanged();
    }
    return accepted;
}

bool PresetSession::selectSpectrumDomain(bool magnitude) {
    const Impl::Mutation mutation(impl->publication);
    const auto operation = impl->history.operation();
    SpectrumGraphicSource source(impl->repo);
    const int previousGroup = source.currentGroup();
    if (!impl->surfaces.finishInput() || !operation.valid()) {
        return false;
    }
    const auto spectrumToken = impl->spectrumPoints.product().pressedToken;
    if (spectrumToken != 0 && (!impl->spectrumPoints.finishInput(spectrumToken) || !operation.valid())) {
        return false;
    }
    if (!source.selectDisplayMode(magnitude)) {
        return false;
    }
    impl->surfaces.retireGroup(previousGroup);
    impl->spectrumLayerParameters.cancelIfRetargeted();
    impl->changed(SpectrumDomainChanged | StateChanged);
    return true;
}

bool PresetSession::selectSourceLayer(const MeshLibrary::LayerTarget& source,
                                    const MeshLibrary::LayerTarget& destination) {
    const auto sourceTarget = source;
    const auto destinationTarget = destination;
    auto* session = impl.get();
    const Impl::Mutation mutation(session->publication);
    const auto lifetime = session->identity;
    const auto operation = session->history.operation();
    auto& layers = session->repo.get<OscillatorLayerState>("OscillatorLayerState");
    const auto admitted = [&] {
        return lifetime->owner == session && operation.valid() && sourceTarget.group == destinationTarget.group
                && (sourceTarget.group == LayerGroups::GroupTime
                    || sourceTarget.group == SpectrumGraphicSource(session->repo).currentGroup())
                && layers.isCurrentTarget(sourceTarget) && session->library.isLayerTarget(destinationTarget);
    };
    if (!admitted() || !session->surfaces.finishInput() || !admitted()) {
        return false;
    }
    const auto spectrum = session->spectrumPoints.product();
    if (spectrum.target.group == sourceTarget.group && spectrum.pressedToken != 0
            && (!session->spectrumPoints.finishInput(spectrum.pressedToken) || !admitted())) {
        return false;
    }
    return admitted() && layers.selectLayer(sourceTarget, destinationTarget);
}

bool PresetSession::setGuideLevel(const GuideCurveLevelState::Target& target,
                                GuideCurveLevelState::Parameter parameter, double value, bool refreshGraphics) {
    const Impl::Mutation mutation(impl->publication);
    const auto change = impl->repo.get<GuideCurveLevelState>("GuideCurveLevelState").setParameter(target, parameter, value);
    if (!change.accepted) {
        return false;
    }
    if (change.targetChanged) {
        impl->history.markModified();
        if (refreshGraphics) {
            impl->prepareGuideLevels(target);
        }
        impl->changed(EditStateChanged | StateChanged);
    }
    return true;
}

bool PresetSession::refreshGuideLevels(const GuideCurveLevelState::Target& target, bool prepareTable) {
    const Impl::Mutation mutation(impl->publication);
    if (!impl->repo.get<GuideCurveLevelState>("GuideCurveLevelState").isCurrentTarget(target)) {
        return false;
    }
    auto& source = impl->repo.get<GuideCurveGraphicSource>("GuideCurveGraphicSource");
    if (prepareTable) {
        source.prepareSelectedTable();
    }
    source.setParameterDetail(false);
    source.refreshBound();
    impl->publication.queueSourceRefresh({ target, false });
    return true;
}

void PresetSession::Impl::prepareGuideLevels(const GuideCurveLevelState::Target& target) {
    repo.get<GuideCurveGraphicSource>("GuideCurveGraphicSource").prepareSelectedTable();
    publication.queueSourceRefresh({ target, false });
}

bool PresetSession::setOscillatorLayer(const OscillatorLayerState::Target& target, OscillatorLayerState::Edit edit, int value) {
    const Impl::Mutation mutation(impl->publication);
    if (edit == OscillatorLayerState::Edit::Scratch) {
        return false;
    }
    auto& owner = impl->repo.get<OscillatorLayerState>("OscillatorLayerState");
    const bool mode = edit == OscillatorLayerState::Edit::Mode;
    if (!(mode ? owner.setMode(target, value) : owner.setActive(target, value != 0))) {
        return false;
    }
    impl->oscillatorLayerChanged(target, edit, true);
    return true;
}

bool PresetSession::commandOscillatorMode(const OscillatorLayerState::Target& target, int mode) {
    const Impl::Mutation mutation(impl->publication);
    const auto result = impl->repo.get<OscillatorLayerState>("OscillatorLayerState").commandMode(target, mode);
    if (result.publish) {
        impl->oscillatorLayerChanged(target, OscillatorLayerState::Edit::Mode, result.changed);
    }
    return result.accepted;
}

void PresetSession::Impl::oscillatorLayerChanged(
        const OscillatorLayerState::Target& target, OscillatorLayerState::Edit edit, bool valueChanged) {
    repo.get<SynthAudioSource>("SynthAudioSource").enablementChanged();
    if (valueChanged) {
        history.markModified();
    }
    const unsigned active = target.group == LayerGroups::GroupTime ? TimeLayerActiveChanged
            : target.group == LayerGroups::GroupSpect ? MagnitudeLayerActiveChanged : PhaseLayerActiveChanged;
    changed((edit == OscillatorLayerState::Edit::Mode ? SpectralLayerModeChanged : active)
            | (valueChanged ? EditStateChanged : 0u) | StateChanged);
}

bool PresetSession::setOscillatorScratch(const OscillatorLayerState::Target& source,
                                       const OscillatorLayerState::ScratchTarget& destination) {
    auto& session = *impl;
    const Impl::Mutation mutation(session.publication);
    auto& owner = session.repo.get<OscillatorLayerState>("OscillatorLayerState");
    return bool(owner.setScratch(source, destination, [&session] {
        session.history.markModified();
        session.changed(ScratchRoutingChanged | EditStateChanged | StateChanged);
    }));
}

CyclePresetFileCommands::Result PresetSession::Impl::savePreset(
        const CyclePresetFileCommands::Context& context,
        const std::function<CyclePresetFileCommands::Result()>& write) {
    using Result = CyclePresetFileCommands::Result;
    const Mutation mutation(publication);
    const auto lifetime = identity;
    const auto generation = library.getLoadGeneration();
    if (!document.isCurrentFileContext(context)) {
        return { Result::Status::Stale, {}, "The preset changed while the Save form was open.", false };
    }
    if (!finishEditsForSave()) {
        return { Result::Status::Failed, {}, "The current edit could not be completed for saving.", false };
    }
    const auto result = write();
    if (result && lifetime->owner != nullptr && generation == library.getLoadGeneration()) {
        // Original successful Save resets the dirty state and undo. Edits were
        // completed before the codec read; clear cannot invert serialized values.
        history.clear();
        title = document.getDocumentName().toStdString();
        publication.clearError();
        changed(EditStateChanged | StateChanged);
    }
    return result;
}

CyclePresetFileCommands::Context PresetSession::captureFileContext() const {
    return impl->document.captureFileContext();
}

bool PresetSession::isCurrentFileContext(const CyclePresetFileCommands::Context& context) const {
    return impl->document.isCurrentFileContext(context);
}

bool PresetSession::canSavePresetOverCurrent() const {
    return impl->repo.get<CyclePresetFileCommands>("CyclePresetFileCommands").canSaveOverCurrent();
}

std::string PresetSession::factoryEmptyFile() const {
    impl->engine.constructDirectories();
    const auto file = impl->repo.get<CyclePresetFileCommands>("CyclePresetFileCommands").factoryEmptyFile();
    return file == juce::File() ? std::string() : file.getFullPathName().toStdString();
}

CyclePresetFileCommands::Result PresetSession::savePreset(CyclePresetFileCommands& commands,
        const CyclePresetFileCommands::Context& context) {
    return impl->savePreset(context, [&commands, &context] { return commands.saveCurrent(context); });
}

CyclePresetFileCommands::Result PresetSession::savePresetAs(CyclePresetFileCommands& commands,
        const CyclePresetFileCommands::SaveAsDefaults& defaults,
        const CyclePresetFileCommands::Request& request) {
    return impl->savePreset(defaults.context, [&commands, &defaults, &request] {
        return commands.saveAs(defaults, request);
    });
}

bool PresetSession::Impl::finishEditsForSave() {
    const auto lifetime = identity;
    const auto generation = library.getLoadGeneration();
    const auto valid = [lifetime, generation] {
        return lifetime->owner != nullptr && !lifetime->owner->publication.loading()
                && lifetime->owner->library.getLoadGeneration() == generation;
    };
    if (!inspector.finishInput() || !valid()) {
        return false;
    }
    if (!surfaces.finishInput() || !valid()) {
        return false;
    }
    if (!envelopeSurface.finishInput() || !valid()) {
        return false;
    }
    if (guidePoints.editing() && !guidePoints.finish()) {
        return false;
    }
    if (!valid()) {
        return false;
    }
    if (timePoints.editing() && !timePoints.finishInput()) {
        return false;
    }
    if (!valid()) {
        return false;
    }
    const auto spectrumToken = spectrumPoints.product().pressedToken;
    if (spectrumToken != 0 && (!spectrumPoints.finishInput(spectrumToken) || !valid())) {
        return false;
    }
    const auto waveshaperToken = waveshaper.points().product().gestureToken;
    if ((waveshaperToken != 0 || waveshaper.points().hasPendingUpdates())
            && (!waveshaper.points().finishInput() || !valid())) {
        return false;
    }
    const auto irToken = irAuthoring.points().product().gestureToken;
    if ((irToken != 0 || irAuthoring.points().hasPendingUpdates())
            && (!irAuthoring.points().finishInput() || !valid())) {
        return false;
    }
    if (edits.active() && !edits.commit()) {
        return false;
    }
    if (!valid()) {
        return false;
    }
    const std::array<ParameterEdits*, 7> parameters {
        &delayEdits, &reverbEdits, &equalizerEdits, &waveshaperEdits,
        &irModellerEdits, &oscillatorEdits, &utilityEdits
    };
    for (auto* parameter : parameters) {
        if (parameter->active() && !parameter->commit()) {
            return false;
        }
        if (!valid()) {
            return false;
        }
    }
    for (auto* source : { &timeLayerParameters, &spectrumLayerParameters }) {
        if (source->active() && !source->commit()) {
            return false;
        }
        if (!valid()) {
            return false;
        }
    }
    if (unisonEditor.editing() && unisonEditor.commitEdit()) {
        history.markModified();
    }
    changed(EditStateChanged | StateChanged);
    return valid() && !history.active() && !unisonEditor.editing();
}

bool PresetSession::Impl::retireSourceEdits(int group) {
    const auto lifetime = identity;
    const auto operation = history.operation();
    if (!surfaces.finishInput() || !operation.valid()) {
        return false;
    }
    const auto spectrum = spectrumPoints.product();
    if (spectrum.target.group == group && spectrum.pressedToken != 0
            && (!spectrumPoints.finishInput(spectrum.pressedToken) || !operation.valid())) {
        return false;
    }
    surfaces.retireGroup(group);
    if (group == LayerGroups::GroupTime) {
        timePoints.retire();
        if (!operation.valid()) {
            return false;
        }
        cancelEdit();
    } else {
        spectrumPoints.retire(group);
    }
    if (lifetime->owner != nullptr && operation.valid()) {
        (group == LayerGroups::GroupTime ? timeLayerParameters : spectrumLayerParameters).cancel();
    }
    return lifetime->owner != nullptr && operation.valid();
}

bool PresetSession::Impl::changeSourceLayerMembership(const MeshLibrary::LayerTarget& target, bool adding) {
    const Mutation mutation(publication);
    const auto lifetime = identity;
    const std::size_t family = target.group == LayerGroups::GroupTime ? 0
            : target.group == LayerGroups::GroupSpect ? 1 : 2;
    uint64_t acceptedSequence {};
    SourceLayerMembership owner(repo);
    const auto accepted = [this, family, &acceptedSequence](SourceLayerMembership::Kind kind, const auto& context) {
        if (kind != SourceLayerMembership::Kind::Append) {
            if (!retireSourceEdits(context.group)) {
                return;
            }
        }
        if (context.group == LayerGroups::GroupTime) {
            // Project the delta before storage callbacks can edit or load again.
            authoring.membershipAccepted(kind, context.layer);
        }
        acceptedSequence = ++sourceMembershipSequences[family];
        history.markModified();
        changed(EditStateChanged | StateChanged);
    };
    const auto result = adding ? owner.add(target, accepted) : owner.remove(target, accepted);
    if (!result || lifetime->owner == nullptr) {
        return static_cast<bool>(result);
    }
    if (target.generation != library.getLoadGeneration() || acceptedSequence != sourceMembershipSequences[family]) {
        return true;
    }
    reconcileSourceMembership(result);
    if (result.kind == SourceLayerMembership::Kind::ResetLast) {
        publication.queueSourceRefresh({ result.current, true });
    }
    changed(SelectionChanged | EditStateChanged | StateChanged);
    return true;
}

void PresetSession::Impl::reconcileSourceMembership(const SourceLayerMembership::Result& result) {
    if (result.current.group == LayerGroups::GroupTime) {
        authoring.membershipChanged(result);
        if (result.selectedBindingChanged) {
            clearSelection();
        }
    }
}

bool PresetSession::changeSourceLayerMembership(const MeshLibrary::LayerTarget& target, bool adding) {
    return impl->changeSourceLayerMembership(target, adding);
}

bool PresetSession::Impl::retireGuideInput(const MeshLibrary::LayerTarget& target) {
    guidePoints.retire(target);
    return publication.notifyGuideInputRetiring(target);
}

bool PresetSession::changeGuideLayerMembership(const MeshLibrary::LayerTarget& target, bool adding) {
    auto& session = *impl;
    const Impl::Mutation mutation(session.publication);
    const auto lifetime = session.identity;
    const auto captured = target;
    GuideLayerMembership owner(session.repo, session.repo.get<GuideCurveGraphicSource>("GuideCurveGraphicSource"));
    const auto accepted = [&session, &owner](GuideLayerMembership::Kind, const auto& context) {
        if (!session.retireGuideInput(context) || !owner.canMutate(context)) {
            return false;
        }
        session.history.markModified();
        session.changed(EditStateChanged | StateChanged);
        return true;
    };
    const auto prepared = [lifetime](const GuideLayerMembership::Result& result) {
        if (auto* owner = lifetime->owner; owner != nullptr && result.previous.generation == owner->library.getLoadGeneration()) {
            SourceLayerRefresh refresh { result.current, result.selectedBindingChanged };
            refresh.graphics = result.globalRefresh ? SourceLayerRefresh::Graphics::Global : SourceLayerRefresh::Graphics::None;
            refresh.bindingPrepared = owner->library.isCurrentLayerTarget(result.current);
            refresh.removedGuideIndex = result.kind == GuideLayerMembership::Kind::Erase ? result.previous.layer : -1;
            owner->publication.queueSourceRefresh(refresh);
            owner->changed(EditStateChanged | StateChanged);
            owner->inspector.guides().choicesChanged();
        }
    };
    const auto result = adding ? owner.add(captured, accepted, prepared) : owner.remove(captured, accepted, prepared);
    return static_cast<bool>(result);
}

SourceMeshChooserSession::Token PresetSession::openSourceMeshChooser(SourceMeshChooserSession& chooser,
        const MeshLibrary::LayerTarget& target) {
    auto& session = *impl;
    const Impl::Mutation mutation(session.publication);
    const auto lifetime = session.identity;
    const auto operation = session.history.operation();
    if (!chooser.canOpen(target)) {
        return 0;
    }
    if (target.group == LayerGroups::GroupTime && session.timePoints.editing() && !session.timePoints.finishInput()) {
        return 0;
    }
    if (!operation.valid()) {
        return 0;
    }
    const auto spectrum = session.spectrumPoints.product();
    if (spectrum.target.group == target.group && spectrum.pressedToken != 0
            && !session.spectrumPoints.finishInput(spectrum.pressedToken)) {
        return 0;
    }
    if (lifetime->owner == nullptr || !operation.valid() || !chooser.canOpen(target)) {
        return 0;
    }
    const auto token = chooser.open(target);
    if (token != 0 && lifetime->owner != nullptr) {
        session.changed(StateChanged | (target.group == LayerGroups::GroupTime ? SelectionChanged : 0u));
    }
    return token;
}

SourceMeshChooserSession::Result PresetSession::replaceSourceMesh(SourceMeshChooserSession& chooser,
        SourceMeshChooserSession::Token token, SourceMeshChooserSession::OwnedMesh mesh) {
    auto& session = *impl;
    const Impl::Mutation mutation(session.publication);
    const auto lifetime = session.identity;
    const auto target = chooser.target(token);
    const auto accepted = [lifetime, &chooser, token](const auto& target, const Mesh& incoming) {
        auto* owner = lifetime->owner;
        if (owner == nullptr) {
            return;
        }
        if (!owner->retireSourceEdits(target.group)) {
            return;
        }
        if (chooser.valid(token)) {
            if (target.group == LayerGroups::GroupTime) {
                owner->authoring.replacementAccepted(target, incoming);
            }
            owner->history.markModified();
            owner->changed(EditStateChanged | StateChanged);
        }
    };
    const auto result = chooser.replace(token, std::move(mesh), accepted);
    if (result && lifetime->owner != nullptr && target.generation == session.library.getLoadGeneration()) {
        session.changed(SelectionChanged | EditStateChanged | StateChanged);
    }
    return result;
}

SourceMeshCommands::Result PresetSession::Impl::editSourceMesh(SourceMeshCommands& commands,
        SourceMeshCommands::Token token, bool doubling) {
    const Mutation mutation(publication);
    const auto lifetime = identity;
    uint64_t generation {};
    const auto before = [lifetime, &generation](const auto& target, const Mesh&) {
        generation = target.generation;
        if (auto* owner = lifetime->owner) {
            owner->retireSourceEdits(target.group);
        }
    };
    const auto prepared = [lifetime, doubling](const auto& result, const Mesh& mesh) {
        if (auto* owner = lifetime->owner) {
            const auto& target = result.currentTarget;
            if (!doubling && target.group == LayerGroups::GroupTime && owner->library.isCurrentLayerTarget(target)) {
                owner->authoring.replacementAccepted(target, mesh);
            }
            owner->history.markModified();
            owner->changed(EditStateChanged | StateChanged);
        }
    };
    const auto result = doubling ? commands.doubleMesh(token, before, prepared) : commands.paste(token, before, prepared);
    if (result && lifetime->owner != nullptr && generation == library.getLoadGeneration()) {
        changed(SelectionChanged | EditStateChanged | StateChanged);
    }
    return result;
}

SourceMeshCommands::Result PresetSession::pasteSourceMesh(SourceMeshCommands& commands, SourceMeshCommands::Token token) {
    return impl->editSourceMesh(commands, token, false);
}

SourceMeshCommands::Result PresetSession::doubleSourceMesh(SourceMeshCommands& commands, SourceMeshCommands::Token token) {
    return impl->editSourceMesh(commands, token, true);
}

GuideMeshChooserSession::Token PresetSession::openGuideMeshChooser(GuideMeshChooserSession& chooser,
        const MeshLibrary::LayerTarget& target) {
    auto& session = *impl;
    const Impl::Mutation mutation(session.publication);
    const auto lifetime = session.identity;
    if (!chooser.canOpen(target) || (session.guidePoints.editing() && !session.guidePoints.finish())
            || lifetime->owner == nullptr || !chooser.canOpen(target) || !session.retireGuideInput(target)) {
        return 0;
    }
    const auto token = chooser.open(target);
    if (token != 0 && lifetime->owner != nullptr) {
        session.changed(StateChanged);
    }
    return token;
}

GuideMeshChooserSession::Result PresetSession::Impl::editGuideMesh(
        const std::function<GuideMeshChooserSession::Result(const GuideMeshChooserSession::Before&,
                const GuideMeshChooserSession::Prepared&)>& edit) {
    const Mutation mutation(publication);
    const auto lifetime = identity;
    const GuideMeshChooserSession::Before before = [lifetime](const auto& target, const Mesh&) {
        auto* owner = lifetime->owner;
        return owner != nullptr && owner->retireGuideInput(target) && lifetime->owner != nullptr;
    };
    const GuideMeshChooserSession::Prepared prepared = [lifetime](const auto& result, const Mesh&) {
        if (auto* owner = lifetime->owner; owner != nullptr
                && result.currentTarget.generation == owner->library.getLoadGeneration()) {
            owner->history.markModified();
            SourceLayerRefresh refresh { result.currentTarget, true };
            refresh.graphics = result.canonicalRefresh ? SourceLayerRefresh::Graphics::Target
                    : SourceLayerRefresh::Graphics::None;
            refresh.bindingPrepared = owner->library.isCurrentLayerTarget(result.currentTarget);
            owner->publication.queueSourceRefresh(refresh);
            owner->changed(EditStateChanged | StateChanged);
        }
    };
    return edit(before, prepared);
}

GuideMeshChooserSession::Result PresetSession::replaceGuideMesh(GuideMeshChooserSession& chooser,
        GuideMeshChooserSession::Token token, GuideMeshChooserSession::OwnedMesh mesh) {
    return impl->editGuideMesh([&](const auto& before, const auto& prepared) {
        return chooser.replace(token, std::move(mesh), before, prepared);
    });
}

GuideMeshCommands::Result PresetSession::pasteGuideMesh(GuideMeshCommands& commands, GuideMeshCommands::Token token) {
    return impl->editGuideMesh([&](const auto& before, const auto& prepared) {
        return commands.paste(token, before, prepared);
    });
}

GuideMeshCommands::Result PresetSession::doubleGuideMesh(GuideMeshCommands& commands, GuideMeshCommands::Token token) {
    return impl->editGuideMesh([&](const auto& before, const auto& prepared) {
        return commands.doubleMesh(token, before, prepared);
    });
}

EnvelopeMeshChooserSession::Token PresetSession::openEnvelopeMeshChooser(EnvelopeMeshChooserSession& chooser,
        const MeshLibrary::LayerTarget& target) {
    auto& session = *impl;
    const Impl::Mutation mutation(session.publication);
    const auto lifetime = session.identity;
    const auto operation = session.history.operation();
    if (!chooser.canOpen(target) || !session.finishEnvelopeInput(operation) || !chooser.canOpen(target)) {
        return 0;
    }
    const auto token = chooser.open(target);
    if (lifetime->owner == nullptr) {
        chooser.cancel(token);
        return 0;
    }
    session.changed(StateChanged);
    return token;
}

bool PresetSession::Impl::finishEnvelopeInput(const SessionHistory::Operation& operation) {
    const auto lifetime = identity;
    if (!operation.valid() || !inspector.finishInput() || lifetime->owner == nullptr || !operation.valid()) {
        return false;
    }
    if (envelopePoints.editing() && !envelopePoints.finishInput()) {
        return false;
    }
    if (lifetime->owner == nullptr || !operation.valid() || !envelopeSurface.finishInput()) {
        return false;
    }
    return lifetime->owner != nullptr && operation.valid();
}

EnvelopeMeshChooserSession::Result PresetSession::Impl::editEnvelopeMesh(
        const std::function<EnvelopeMeshChooserSession::Result(const EnvelopeMeshChooserSession::Before&,
                const EnvelopeMeshChooserSession::Prepared&)>& edit) {
    const Mutation mutation(publication);
    const auto lifetime = identity;
    const auto operation = history.operation();
    const EnvelopeMeshChooserSession::Before before = [lifetime, &operation](const auto& target, const Mesh& incoming) {
        auto* owner = lifetime->owner;
        if (owner == nullptr || !owner->finishEnvelopeInput(operation)
                || !owner->envelopeSurface.beforeMeshReplacement(target, incoming)) {
            return false;
        }
        owner->envelopePoints.retire();
        owner->envelopeSurface.retire();
        return lifetime->owner != nullptr && operation.valid()
                && EnvelopeMeshChooserSession::canOpen(owner->repo, target);
    };
    const EnvelopeMeshChooserSession::Prepared prepared = [lifetime](const auto& result, const Mesh&) {
        auto* owner = lifetime->owner;
        if (owner == nullptr || !owner->library.isCurrentLayerTarget(result.currentTarget)) {
            return;
        }
        owner->history.markModified();
        SourceLayerRefresh refresh { result.currentTarget, true };
        refresh.graphics = result.canonicalRefresh ? SourceLayerRefresh::Graphics::Target
                : SourceLayerRefresh::Graphics::None;
        refresh.bindingPrepared = result.bindingPrepared;
        owner->publication.queueSourceRefresh(refresh);
        owner->changed(SelectionChanged | EditStateChanged | StateChanged);
    };
    return edit(before, prepared);
}

EnvelopeMeshChooserSession::Result PresetSession::replaceEnvelopeMesh(EnvelopeMeshChooserSession& chooser,
        EnvelopeMeshChooserSession::Token token, EnvelopeMeshChooserSession::OwnedMesh mesh) {
    return impl->editEnvelopeMesh([&](const auto& before, const auto& prepared) {
        return chooser.replace(token, std::move(mesh), before, prepared);
    });
}

EnvelopeMeshCommands::Result PresetSession::pasteEnvelopeMesh(EnvelopeMeshCommands& commands,
        EnvelopeMeshCommands::Token token) {
    return impl->editEnvelopeMesh([&](const auto& before, const auto& prepared) {
        return commands.paste(token, before, prepared);
    });
}

std::function<void(const MeshLibrary::LayerTarget&)> PresetSession::envelopePreviewCompletion() const {
    const auto lifetime = impl->identity;
    return [lifetime](const auto& target) {
        auto* owner = lifetime->owner;
        if (owner == nullptr || !owner->library.isCurrentLayerTarget(target)
                || target.group != EnvelopeEditorState(owner->repo).currentGroup()) {
            return;
        }
        const Impl::Mutation mutation(owner->publication);
        SourceLayerRefresh refresh { target, false };
        refresh.graphics = SourceLayerRefresh::Graphics::None;
        refresh.bindingPrepared = true;
        owner->publication.queueSourceRefresh(refresh);
        owner->changed(EditStateChanged);
    };
}

bool PresetSession::moveSourceLayer(const MeshLibrary::LayerTarget& target, bool up) {
    auto& session = *impl;
    const Impl::Mutation mutation(session.publication);
    const auto lifetime = session.identity;
    if (target.group != SpectrumGraphicSource(session.repo).currentGroup()
            || !SourceLayerMembership(session.repo).canMutate(target)) {
        return false;
    }
    const auto operation = session.history.operation();
    if (!session.surfaces.finishInput() || !operation.valid()) {
        return false;
    }
    const auto spectrum = session.spectrumPoints.product();
    if (spectrum.target.group == target.group && spectrum.pressedToken != 0
            && (!session.spectrumPoints.finishInput(spectrum.pressedToken) || !operation.valid())) {
        return false;
    }
    if (!SourceLayerMembership(session.repo).canMutate(target)) {
        return false;
    }
    const auto result = session.library.moveCurrentLayer(target, up);
    if (!result || lifetime->owner == nullptr) {
        return static_cast<bool>(result);
    }
    if (target.generation != session.library.getLoadGeneration()) {
        return true;
    }
    if (result.status == MeshLibrary::LayerMoveResult::Status::Moved) {
        session.history.markModified();
        session.changed(SelectionChanged | EditStateChanged | StateChanged);
    } else {
        session.publication.queueSourceRefresh({ result.currentTarget, false });
        session.changed(StateChanged);
    }
    return true;
}

MorphCoordinates PresetSession::morph() const {
    const auto snapshot = impl->morph.snapshot();
    return { static_cast<float>(snapshot.values[0]), static_cast<float>(snapshot.values[1]),
             static_cast<float>(snapshot.values[2]) };
}

const std::string& PresetSession::title() const { return impl->title; }
const std::string& PresetSession::error() const { return impl->publication.error(); }
int PresetSession::selectedLayer() const { return impl->selectedLayer(); }
const std::vector<std::string>& PresetSession::layerNames() const { return impl->authoring.layerNames(); }
int PresetSession::selectedVertex() const { return impl->selectedVertex(); }
bool PresetSession::canUndo() const { return !impl->unisonEditor.editing() && impl->history.canUndo(); }
bool PresetSession::canRedo() const { return !impl->unisonEditor.editing() && impl->history.canRedo(); }
std::string PresetSession::undoDescription() const { return impl->history.undoDescription(); }
std::string PresetSession::redoDescription() const { return impl->history.redoDescription(); }
bool PresetSession::canSelectedCommand(SelectedCommandKind kind) const { return impl->inspector.canSelectedCommand(kind); }
SelectedCommand PresetSession::captureSelectedCommand(SelectedCommandKind kind) const {
    return impl->inspector.captureSelectedCommand(kind);
}
bool PresetSession::canEraseSelected() const { return canSelectedCommand(SelectedCommandKind::Erase); }
EraseSelectedCommand PresetSession::captureEraseSelected() const { return captureSelectedCommand(SelectedCommandKind::Erase); }
bool PresetSession::isEditing() const { return impl->history.active() || impl->unisonEditor.editing(); }
bool PresetSession::modified() const { return impl->history.modified(); }
MorphDragState& PresetSession::morphDrag() { return impl->morphDrag; }
GuidePointEditor& PresetSession::guidePoints() { return impl->guidePoints; }
TimePointEditor& PresetSession::timePoints() { return impl->timePoints; }
EnvelopePointSelection& PresetSession::envelopePoints() { return impl->envelopePoints; }
SpectrumPointSelection& PresetSession::spectrumPoints() { return impl->spectrumPoints; }
WaveshaperPointEditor& PresetSession::waveshaperPoints() { return impl->waveshaper.points(); }
WaveshaperAuthoring& PresetSession::waveshaperAuthoring() { return impl->waveshaper; }
IrModellerAuthoring& PresetSession::irModellerAuthoring() { return impl->irAuthoring; }
FlatPointEditor& PresetSession::irModellerPoints() { return impl->irAuthoring.points(); }
SurfaceAuthoring& PresetSession::surfaces() { return impl->surfaces; }
EnvelopeSurfaceAuthoring& PresetSession::envelopeSurfaceAuthoring() { return impl->envelopeSurface; }

bool PresetSession::withEnvelopeInput(const std::function<bool(EnvelopePointSelection&)>& operation) {
    const Impl::Mutation mutation(impl->publication);
    return operation(impl->envelopePoints);
}

void PresetSession::retireEnvelopeInput() {
    impl->envelopePoints.retire();
    impl->envelopeSurface.retireInput();
}

bool PresetSession::applyEnvelopeCommand(const std::function<EnvelopeEditorState::Result()>& command) {
    const Impl::Mutation mutation(impl->publication);
    const auto lifetime = impl->identity;
    EnvelopeEditorState::Result result;
    {
        const juce::ScopedLock lock(impl->repo.get<SynthAudioSource>("SynthAudioSource").getLock());
        result = command();
    }
    if (lifetime->owner != nullptr) {
        envelopeChanged(result);
    }
    return static_cast<bool>(result);
}

int PresetSession::authoringTool() const {
    return AuthoringToolState(impl->repo).selected();
}

bool PresetSession::selectAuthoringTool(int tool) {
    auto* session = impl.get();
    if (!AuthoringToolState::selectable(tool) || tool == AuthoringToolState(session->repo).selected()) {
        return false;
    }
    const auto operation = session->history.operation();
    if (!session->surfaces.finishInput() || !operation.valid()) {
        return false;
    }
    if (!session->envelopeSurface.finishInput() || !operation.valid()) {
        return false;
    }
    session->envelopeSurface.finishView();
    if (session->timePoints.editing() && !session->timePoints.finishInput()) {
        return false;
    }
    if (!operation.valid()) {
        return false;
    }
    if (session->envelopePoints.editing() && !session->envelopePoints.finishInput()) {
        return false;
    }
    if (!operation.valid()) {
        return false;
    }
    const auto spectrumToken = session->spectrumPoints.product().pressedToken;
    if (spectrumToken != 0 && (!session->spectrumPoints.finishInput(spectrumToken) || !operation.valid())) {
        return false;
    }
    const auto waveshaperToken = session->waveshaper.points().product().gestureToken;
    if ((waveshaperToken != 0 || session->waveshaper.points().hasPendingUpdates())
            && (!session->waveshaper.points().finishInput() || !operation.valid())) {
        return false;
    }
    const auto irToken = session->irAuthoring.points().product().gestureToken;
    if ((irToken != 0 || session->irAuthoring.points().hasPendingUpdates())
            && (!session->irAuthoring.points().finishInput() || !operation.valid())) {
        return false;
    }
    if (!session->guidePoints.selectTool(tool) || !operation.valid()) {
        return false;
    }
    session->changed(StateChanged);
    return operation.valid();
}

VertexPropertiesEditor& PresetSession::vertexProperties() { return impl->inspector.scalars(); }
VertexGuideEdits& PresetSession::vertexGuides() { return impl->inspector.guides(); }

ParameterEdits& PresetSession::delayEdits() { return impl->delayEdits; }
ParameterEdits& PresetSession::reverbEdits() { return impl->reverbEdits; }
ParameterEdits& PresetSession::equalizerEdits() { return impl->equalizerEdits; }
ParameterEdits& PresetSession::waveshaperEdits() { return impl->waveshaperEdits; }
ParameterEdits& PresetSession::irModellerEdits() { return impl->irModellerEdits; }
ParameterEdits& PresetSession::oscillatorEdits() { return impl->oscillatorEdits; }
ParameterEdits& PresetSession::utilityEdits() { return impl->utilityEdits; }
SourceLayerParameterEdits& PresetSession::sourceLayerParameters(bool spectral) {
    return spectral ? impl->spectrumLayerParameters : impl->timeLayerParameters;
}
UnisonEditorState& PresetSession::unisonEditor() { return impl->unisonEditor; }

void PresetSession::unisonChanged(bool persisted) {
    const Impl::Mutation mutation(impl->publication);
    if (persisted) {
        impl->history.markModified();
    }
    impl->changed(UnisonChanged | EditStateChanged | StateChanged);
}

void PresetSession::envelopeChanged(const EnvelopeEditorState::Result& result) {
    if (!result) {
        return;
    }
    const Impl::Mutation mutation(impl->publication);
    if (result.persisted) {
        impl->history.markModified();
    }
    using Edit = EnvelopeEditorState;
    const unsigned activity = (result.changes & Edit::Enablement) != 0 ? EnvelopeActivationChanged : 0u;
    const bool graphical = result.globalRefresh || (result.changes & (Edit::Enablement | Edit::Grid | Edit::Structure)) != 0;
    const unsigned graphics = graphical ? EnvelopeGraphicChanged : 0u;
    const unsigned global = result.globalRefresh && (result.changes & Edit::Structure) != 0
            ? EnvelopeGraphicGlobalChanged : 0u;
    impl->changed(EnvelopeChanged | activity | graphics | global | EditStateChanged | StateChanged);
}

void PresetSession::markModified(unsigned changes) {
    const Impl::Mutation mutation(impl->publication);
    impl->history.markModified();
    impl->changed(changes | EditStateChanged | StateChanged);
}

void PresetSession::vertexDisplayChanged() {
    impl->publication.vertexDisplayChanged();
}

void PresetSession::processingStageChanged() {
    impl->publication.processingStageChanged();
}

void PresetSession::detailReductionChanged() {
    const auto lifetime = impl->identity;
    const auto context = impl->document.captureFileContext();
    if (impl->engine.hasGraphicRasterizers()) {
        TimeGraphicSource(impl->repo).setParameterDetail(false);
    }
    if (auto* owner = lifetime->owner; owner != nullptr && owner->document.isCurrentFileContext(context)) {
        owner->publication.detailReductionChanged();
    }
}

int PresetSession::vertexCount() const { return impl->authoring.vertexCount(); }
int PresetSession::cubeCount() const { return impl->authoring.cubeCount(); }

OperationCounts PresetSession::operationCounts() const {
    auto counts = impl->counts;
    const auto edits = impl->edits.operationCounts();
    counts.scalarPreparations = edits.preparations;
    counts.scalarWrites = edits.writes;
    counts.historyEntries = impl->history.operationCounts().entries;
    const auto delay = impl->delayEdits.operationCounts();
    const auto reverb = impl->reverbEdits.operationCounts();
    const auto equalizer = impl->equalizerEdits.operationCounts();
    const auto waveshaper = impl->waveshaperEdits.operationCounts();
    const auto irModeller = impl->irModellerEdits.operationCounts();
    const auto oscillator = impl->oscillatorEdits.operationCounts();
    const auto utility = impl->utilityEdits.operationCounts();
    const auto timeLayer = impl->timeLayerParameters.operationCounts();
    const auto spectrumLayer = impl->spectrumLayerParameters.operationCounts();
    counts.parameterReads = delay.reads + reverb.reads + equalizer.reads + waveshaper.reads
            + irModeller.reads + oscillator.reads + utility.reads + timeLayer.reads + spectrumLayer.reads;
    counts.parameterWrites = delay.writes + reverb.writes + equalizer.writes + waveshaper.writes
            + irModeller.writes + oscillator.writes + utility.writes + timeLayer.writes + spectrumLayer.writes;
    return counts;
}

bool PresetSession::selectVertex(int index) {
    const Impl::Mutation mutation(impl->publication);
    return impl->selectVertex(index);
}

void PresetSession::clearSelection() {
    const Impl::Mutation mutation(impl->publication);
    impl->clearSelection();
}

AuthoredVertex PresetSession::selectedVertexValues() const { return impl->authoring.selectedVertexValues(); }

std::optional<CubeSelectionSnapshot> PresetSession::selectedCube() const {
    ++impl->counts.selectedCubeLookups;
    return impl->inspector.scalars().hasFocus() ? impl->inspector.scalars().selectedCube() : impl->authoring.selectedCube();
}

bool PresetSession::canEditAmplitude() const { return impl->authoring.canEditAmplitude(); }

bool PresetSession::beginAmplitudeEdit() {
    const Impl::Mutation mutation(impl->publication);
    if (!canEditAmplitude() || impl->edits.active()) {
        return false;
    }
    ++impl->counts.targetLookups;
    const bool began = impl->edits.begin(impl->authoring.amplitudeTarget());
    impl->changed(EditStateChanged | StateChanged);
    return began;
}

bool PresetSession::updateAmplitude(float value) {
    const Impl::Mutation mutation(impl->publication);
    const bool updated = impl->edits.update(value);
    impl->changed(StateChanged | (updated ? EditStateChanged | GeometryChanged : 0u), updated);
    return updated;
}

bool PresetSession::commitAmplitudeEdit() {
    const Impl::Mutation mutation(impl->publication);
    const bool committed = impl->edits.commit();
    if (committed) {
        impl->changed(EditStateChanged | StateChanged);
    }
    return committed;
}

bool PresetSession::cancelAmplitudeEdit() {
    const Impl::Mutation mutation(impl->publication);
    return impl->cancelEdit();
}

bool PresetSession::undo() {
    const Impl::Mutation mutation(impl->publication);
    return impl->replay(false);
}

bool PresetSession::redo() {
    const Impl::Mutation mutation(impl->publication);
    return impl->replay(true);
}

}
