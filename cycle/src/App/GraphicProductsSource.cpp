#include <algorithm>
#include <utility>

#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>

#include "GraphicProductsSource.h"
#include "CycleLayerGroups.h"
#include "CycleMorphDocument.h"
#include "EnvelopeGraphicSource.h"
#include "IrModellerGraphicSource.h"
#include "../Audio/GuideCurveRuntime.h"
#include "../Audio/OscillatorLayerState.h"
#include "../Audio/SynthAudioSource.h"
#include "../UI/VisualDsp.h"
#include "../Updating/GraphicRefreshPlan.h"
#include "../Util/CycleEnums.h"

void GraphicProductsSource::Request::add(Refresh kind) {
    refreshes[static_cast<std::size_t>(kind)] = true;
}

void GraphicProductsSource::Request::requireAuthoredInputs() {
    authoredInputsRequired = true;
    add(Refresh::All);
}

void GraphicProductsSource::Request::addEnvelope(int group) {
    if (group >= 0 && group < static_cast<int>(envelopes.size())) {
        envelopes[static_cast<std::size_t>(group)] = true;
    } else {
        invalidEnvelope = true;
    }
}

void GraphicProductsSource::Request::addEnvelope(const MeshLibrary::LayerTarget& target, EnvelopeOrigin origin) {
    if (target.group < 0 || target.group >= static_cast<int>(envelopes.size())) {
        invalidEnvelope = true;
        return;
    }
    const auto existing = std::find_if(envelopeTargets.begin(), envelopeTargets.end(), [&](const auto& previous) {
        return previous.target.generation == target.generation && previous.target.slot == target.slot
                && previous.target.group == target.group && previous.target.layer == target.layer && previous.origin == origin;
    });
    if (existing == envelopeTargets.end()) {
        envelopeTargets.push_back({ target, origin });
    }
}

void GraphicProductsSource::Request::addGuide(int channel) {
    if (std::find(guideChannels.begin(), guideChannels.end(), channel) == guideChannels.end()) {
        guideChannels.push_back(channel);
    }
}

void GraphicProductsSource::Request::removeGuideChannel(int removedIndex) {
    for (auto& channel : guideChannels) {
        channel = MeshLibrary::guideReferenceAfterRemoval(channel, removedIndex);
    }
    guideChannels.erase(std::remove_if(guideChannels.begin(), guideChannels.end(),
            [](int channel) { return channel < 0; }), guideChannels.end());
}

void GraphicProductsSource::Request::addIrSource(const MeshLibrary::LayerTarget& target) {
    irSource = target;
}

void GraphicProductsSource::Request::addIrDetail(const MeshLibrary::LayerTarget& target, bool reduced) {
    irDetail = IrDetail { target, reduced };
}

bool GraphicProductsSource::Request::empty() const {
    return !irSource && !irDetail && !displayMode && preparationEmpty();
}

bool GraphicProductsSource::Request::changesScratchInputs() const {
    return refreshes[static_cast<std::size_t>(Refresh::All)]
            || envelopes[LayerGroups::GroupScratch] || guide || !guideChannels.empty() || invalidEnvelope
            || std::any_of(envelopeTargets.begin(), envelopeTargets.end(), [](const auto& target) {
        return target.origin == EnvelopeOrigin::LayerDependency && target.target.group == LayerGroups::GroupScratch;
    });
}

bool GraphicProductsSource::Request::preparationEmpty() const {
    const auto requested = [](bool value) { return value; };
    return !guide && guideChannels.empty() && envelopeTargets.empty() && !invalidEnvelope
            && std::none_of(refreshes.begin(), refreshes.end(), requested)
            && std::none_of(envelopes.begin(), envelopes.end(), requested);
}

void GraphicProductsSource::PreparationPlan::includeStage(int stage, bool admitRuntime) {
    if (stage >= 0) {
        firstStage = firstStage < 0 ? stage : std::min(firstStage, stage);
        validateStages |= admitRuntime;
    }
}

GraphicProductsSource::GraphicProductsSource(SingletonRepo& repo) :
        repo     (repo)
    ,   visual   (repo.get<VisualDsp>("VisualDsp"))
    ,   library  (repo.get<MeshLibrary>("MeshLibrary"))
    ,   guides   (repo.get<GuideCurveRuntime>("GuideCurveRuntime"))
    ,   morph    (repo.get<CycleMorphDocument>("CycleMorphDocument"))
    ,   settings (repo.get<Settings>("Settings"))
    ,   source   (repo.get<SynthAudioSource>("SynthAudioSource")) {
}

GraphicProductsSource::Status GraphicProductsSource::validateLayer(int group, int index) {
    const auto& layers = library.getLayerGroup(group);
    if (layers.availability != MeshLibrary::Availability::Available
            || !juce::isPositiveAndBelow(index, layers.size())) {
        return Status::SourceUnavailable;
    }
    const auto& layer = layers.layers[static_cast<std::size_t>(index)];
    if (layer.availability != MeshLibrary::Availability::Available || layer.mesh == nullptr) {
        return Status::SourceUnavailable;
    }
    ++work.dependencyMeshes;
    if (group >= LayerGroups::GroupTime && group <= LayerGroups::GroupPhase) {
        ++work.sourceGeometryValidations[static_cast<std::size_t>(group - LayerGroups::GroupTime)];
    }
    return GuideCurveRuntime::referencesAvailable(*layer.mesh, &guides)
            ? Status::Ready : Status::GuidesUnavailable;
}

GraphicProductsSource::Status GraphicProductsSource::validateOscillatorGroup(int group) {
    ++work.oscillatorValidations;
    const auto& layers = library.getLayerGroup(group);
    if (layers.availability != MeshLibrary::Availability::Available) {
        return Status::SourceUnavailable;
    }
    for (int index = 0; index < layers.size(); ++index) {
        ++work.sourceLayerVisits[static_cast<std::size_t>(group - LayerGroups::GroupTime)];
        const auto* props = layers.layers[static_cast<std::size_t>(index)].props;
        if (props == nullptr) {
            return Status::SourceUnavailable;
        }
        if (props->active) {
            const auto status = validateLayer(group, index);
            if (status != Status::Ready) {
                return status;
            }
        }
    }
    return Status::Ready;
}

GraphicProductsSource::Status GraphicProductsSource::validateEnvelope(int group) {
    if (library.getCurrentEnvProps(group) == nullptr) {
        return Status::SourceUnavailable;
    }
    const auto& layers = library.getLayerGroup(group);
    const int first = group == LayerGroups::GroupScratch ? 0 : layers.current;
    const int end = group == LayerGroups::GroupScratch ? layers.size() : layers.current + 1;
    for (int index = first; index < end; ++index) {
        const auto* props = library.getEnvProps(group, index);
        if (props == nullptr || library.getEnvMesh(group, index) == nullptr) {
            return Status::SourceUnavailable;
        }
        // Scratch preparation visits active layers, then restores the selected one.
        if (index != layers.current && !props->active) {
            continue;
        }
        const auto status = validateLayer(group, index);
        if (status != Status::Ready) {
            return status;
        }
    }
    return Status::Ready;
}

GraphicProductsSource::Status GraphicProductsSource::validateEnvelopes() {
    for (int group : { LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch }) {
        const auto status = validateEnvelope(group);
        if (status != Status::Ready) {
            return status;
        }
    }
    return Status::Ready;
}

GraphicProductsSource::Status GraphicProductsSource::validateEffects(int viewStage) {
    if (viewStage < ViewStages::PostFX) {
        return Status::Ready;
    }
    const std::array<std::pair<int, bool>, 2> effects {{
        { LayerGroups::GroupWaveshaper, source.getWaveshaper().isEnabled() },
        { LayerGroups::GroupIrModeller, source.getIrModeller().willBeEnabled()
                && !source.getIrModeller().isWavLoaded() }
    }};
    for (const auto& effect : effects) {
        if (effect.second) {
            const auto status = validateLayer(effect.first, library.getCurrentIndex(effect.first));
            if (status != Status::Ready) {
                return status;
            }
        }
    }
    return Status::Ready;
}

GraphicProductsSource::Status GraphicProductsSource::validateInputs(
        int first, int viewStage, bool allEnvelopes) {
    if (first <= VisualDsp::FFTStage) {
        for (int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
            if ((group == LayerGroups::GroupTime && first > VisualDsp::TimeStage)
                    || (group == LayerGroups::GroupSpect && !settings.getGlobalSetting(AppSettings::FilterEnabled))
                    || (group == LayerGroups::GroupPhase && !settings.getGlobalSetting(AppSettings::PhaseEnabled))) {
                continue;
            }
            const auto status = validateOscillatorGroup(group);
            if (status != Status::Ready) {
                return status;
            }
        }
        // processFrequency updates the Pitch waveform even when its playback is disabled.
        // Volume and Scratch instead consume certified grids unless explicitly rasterized.
        const auto status = allEnvelopes ? validateEnvelopes() : validateEnvelope(LayerGroups::GroupPitch);
        if (status != Status::Ready) {
            return status;
        }
    }
    return validateEffects(viewStage);
}

GraphicProductsSource::Status GraphicProductsSource::validatePreparation(
        const PreparationPlan& plan, int viewStage) {
    for (const int channel : plan.requiredGuides) {
        if (!guides.isAvailable(channel)) {
            return Status::GuidesUnavailable;
        }
    }
    if (plan.validateStages) {
        const auto status = validateInputs(plan.firstStage, viewStage, plan.all);
        if (status != Status::Ready || plan.all) {
            return status;
        }
    }
    for (std::size_t group = 0; group < plan.envelopes.size(); ++group) {
        // Runtime Pitch is already admitted when the chain actually consumes it.
        if (!plan.envelopes[group] || (plan.validateStages && plan.firstStage <= VisualDsp::FFTStage
                && group == LayerGroups::GroupPitch)) {
            continue;
        }
        const auto status = validateEnvelope(static_cast<int>(group));
        if (status != Status::Ready) {
            return status;
        }
    }
    return Status::Ready;
}

bool GraphicProductsSource::upstreamMatches(int width, int viewStage) const {
    return preparedWidth == width && preparedStage == viewStage
            && preparedAxis == morph.getPrimaryDimension() && preparedGeneration == library.getLoadGeneration();
}

void GraphicProductsSource::bindEnvelope(int group) {
    auto* rasterizer = EnvelopeGraphicSource(repo).envelopeRasterizer(group);
    rasterizer->setMesh(library.getCurrentEnvMesh(group));
    rasterizer->setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue));
    MorphPosition position = morph.getMorphPosition();
    position.resetTime();
    rasterizer->setMorphPosition(position);
}

void GraphicProductsSource::restoreInputs(
        int width, const GraphicPreparationObservation::Handle& observation) {
    const GraphicPreparationObservation::Span span(observation, GraphicPreparationObservation::Phase::RestoreInputs);
    constexpr std::array<const char*, 3> names { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" };
    constexpr std::array<int, 3> groups { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase };
    for (std::size_t index = 0; index < names.size(); ++index) {
        auto& rasterizer = repo.get<GraphicRasterizer>(names[index]);
        rasterizer.setMesh(library.getEffectiveMesh(groups[index]));
        rasterizer.pullModPositionAndAdjust();
    }

    for (int group : { LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch }) {
        bindEnvelope(group);
    }
    visual.rasterizeAllEnvs(width);
    ++work.envelopeGrids;
    for (auto& count : work.envelopes) {
        ++count;
    }
}

void GraphicProductsSource::rasterizeEnvelope(int group, int width) {
    if (group != LayerGroups::GroupWavePitch) {
        bindEnvelope(group);
        ++work.envelopes[static_cast<std::size_t>(group)];
    }
    visual.rasterizeEnv(group, width);
}

void GraphicProductsSource::pullScratchPositions() {
    repo.get<TimeRasterizer>("TimeRasterizer").pullModPositionAndAdjust();
    repo.get<SpectRasterizer>("SpectRasterizer").pullModPositionAndAdjust();
    repo.get<PhaseRasterizer>("PhaseRasterizer").pullModPositionAndAdjust();
}

void GraphicProductsSource::rasterizeEnvelopes(
        const PreparationPlan& plan, int width, const GraphicPreparationObservation::Handle& observation) {
    const GraphicPreparationObservation::Span span(observation, GraphicPreparationObservation::Phase::EnvelopeInputs);
    if (plan.scratchUpdate) {
        rasterizeEnvelope(LayerGroups::GroupScratch, width);
        pullScratchPositions();
        source.setPendingGlobalRaster();
    }
    if (plan.currentEnvelope >= 0) {
        // C1's EnvelopeDelegate remains separate from ScratchUpdate, even for Scratch.
        rasterizeEnvelope(plan.currentEnvelope, width);
    }
    for (std::size_t group = 0; group < plan.envelopes.size(); ++group) {
        if (plan.envelopes[group] && static_cast<int>(group) != plan.currentEnvelope
                && !(group == LayerGroups::GroupScratch && plan.scratchUpdate)) {
            rasterizeEnvelope(static_cast<int>(group), width);
        }
    }
}

int GraphicProductsSource::firstStage(Refresh kind, int viewStage) {
    switch (kind) {
        case Refresh::All:
        case Refresh::Unison:
            return VisualDsp::TimeStage;
        case Refresh::Oscillator:
            return GraphicRefreshPlan::envelopeStageEnabled(viewStage) ? VisualDsp::EnvStage : -1;
        case Refresh::Spectrum:
            return GraphicRefreshPlan::envelopeStageEnabled(viewStage) ? VisualDsp::EnvStage : VisualDsp::FFTStage;
        case Refresh::Effects:
            return viewStage >= ViewStages::PostFX ? VisualDsp::FXStage : -1;
    }
    return -1;
}

int GraphicProductsSource::firstDependencyStage(const GraphicRefreshPlan& plan) {
    if (plan.contains(GraphicRefreshPlan::Target::Time)) {
        return VisualDsp::TimeStage;
    }
    return plan.contains(GraphicRefreshPlan::Target::Spectrum) || plan.contains(GraphicRefreshPlan::Target::Envelope)
            ? VisualDsp::EnvStage : -1;
}

void GraphicProductsSource::includeGuide(PreparationPlan& plan, int viewStage, int channel) {
    ++work.guideDependencyQueries;
    const GraphicRefreshPlan guide(library.getMeshTypesAffectedByLayer(LayerGroups::GroupGuideCurve, channel), viewStage);
    if (guide.begin() != guide.end()) {
        plan.requiredGuides.push_back(channel);
    }
    plan.includeStage(firstDependencyStage(guide), true);
    if (guide.contains(GraphicRefreshPlan::Target::Scratch)) {
        plan.scratchUpdate = true;
        plan.guideEnvelopes[LayerGroups::GroupScratch] = true;
    }
    if (guide.contains(GraphicRefreshPlan::Target::Envelope)) {
        plan.currentEnvelope = settings.getGlobalSetting(AppSettings::CurrentEnvGroup);
        if (plan.currentEnvelope >= 0 && plan.currentEnvelope < static_cast<int>(plan.envelopes.size())) {
            plan.envelopes[static_cast<std::size_t>(plan.currentEnvelope)] = true;
            plan.guideEnvelopes[static_cast<std::size_t>(plan.currentEnvelope)] = true;
        }
    }
}

void GraphicProductsSource::includeEnvelope(PreparationPlan& plan, const Request::EnvelopeTarget& envelope,
                                           std::vector<int>& scratchChannels) {
    const auto& target = envelope.target;
    if (!library.isLayerTarget(target)) {
        return;
    }
    if (envelope.origin == EnvelopeOrigin::Delegate) {
        if (library.isCurrentLayerTarget(target)
                && target.group == settings.getGlobalSetting(AppSettings::CurrentEnvGroup)) {
            plan.currentEnvelope = target.group;
            plan.envelopes[static_cast<std::size_t>(target.group)] = true;
        }
    } else if (target.group == LayerGroups::GroupScratch) {
        plan.scratchUpdate = true;
        if (std::find(scratchChannels.begin(), scratchChannels.end(), target.layer) == scratchChannels.end()) {
            scratchChannels.push_back(target.layer);
        }
    } else if (library.isCurrentLayerTarget(target)) {
        plan.envelopes[static_cast<std::size_t>(target.group)] = true;
    }
}

GraphicProductsSource::PreparationPlan GraphicProductsSource::planPreparation(
        const Request& request, int width, int viewStage) {
    PreparationPlan plan;
    plan.envelopes = request.envelopes;
    plan.scratchUpdate = request.envelopes[LayerGroups::GroupScratch];
    if (request.guide) {
        const int channel = library.getCurrentIndex(LayerGroups::GroupGuideCurve);
        if (std::find(request.guideChannels.begin(), request.guideChannels.end(), channel) == request.guideChannels.end()) {
            includeGuide(plan, viewStage, channel);
        }
    }
    for (const int channel : request.guideChannels) {
        includeGuide(plan, viewStage, channel);
    }
    std::vector<int> scratchChannels;
    if (plan.scratchUpdate) {
        scratchChannels.push_back(library.getCurrentIndex(LayerGroups::GroupScratch));
    }
    for (const auto& target : request.envelopeTargets) {
        includeEnvelope(plan, target, scratchChannels);
    }
    const auto requested = [](bool value) { return value; };
    const bool preparationRequested = request.guide || !request.guideChannels.empty() || plan.scratchUpdate
            || std::any_of(request.refreshes.begin(), request.refreshes.end(), requested)
            || std::any_of(plan.envelopes.begin(), plan.envelopes.end(), requested);
    plan.all = request.refreshes[static_cast<std::size_t>(Refresh::All)]
            || (preparationRequested && !upstreamMatches(width, viewStage));
    if (plan.all) {
        plan.includeStage(VisualDsp::TimeStage, true);
        return plan;
    }
    for (std::size_t kind = 0; kind < request.refreshes.size(); ++kind) {
        if (request.refreshes[kind]) {
            plan.includeStage(firstStage(static_cast<Refresh>(kind), viewStage), true);
        }
    }
    for (int group : { LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch }) {
        if (plan.envelopes[static_cast<std::size_t>(group)]
                && (group != LayerGroups::GroupScratch || plan.currentEnvelope == group)) {
            plan.includeStage(GraphicRefreshPlan::envelopeStageEnabled(viewStage) ? VisualDsp::EnvStage : -1);
        }
    }
    if (plan.scratchUpdate) {
        plan.envelopes[LayerGroups::GroupScratch] = true;
        if (GraphicRefreshPlan::envelopeStageEnabled(viewStage)) {
            for (const int channel : scratchChannels) {
                ++work.scratchDependencyQueries;
                plan.includeStage(firstDependencyStage(GraphicRefreshPlan(
                        library.getMeshTypesAffectedByLayer(LayerGroups::GroupScratch, channel), viewStage)));
            }
        }
    }
    return plan;
}

void GraphicProductsSource::prepareStages(
        int width, int viewStage, int firstStage, const GraphicPreparationObservation::Handle& observation) {
    const VisualDsp::Preparation preparation { width, { false, false, false, effectsDetail.isDetailReduced() } };
    for (int stage = firstStage; stage <= VisualDsp::FXStage; ++stage) {
        if ((stage == VisualDsp::EnvStage && !GraphicRefreshPlan::envelopeStageEnabled(viewStage))
                || (stage == VisualDsp::FXStage && viewStage < ViewStages::PostFX)) {
            continue;
        }
        visual.prepareStage(static_cast<VisualDsp::StageType>(stage), preparation, observation);
        ++work.stages[static_cast<std::size_t>(stage)];
    }
}

void GraphicProductsSource::copyColumns(
        NumericColumns& product, const std::vector<Column>& columns, int viewStage) {
    product.stage = viewStage;
    product.records.reserve(columns.size());
    std::size_t total = 0;
    for (const auto& column : columns) {
        product.records.push_back({ total, column.size(), column.x, column.midiKey });
        total += static_cast<std::size_t>(column.size());
    }
    product.samples.resize(total);
    for (std::size_t index = 0; index < columns.size(); ++index) {
        const auto& record = product.records[index];
        columns[index].copyTo(Buffer<float>(product.samples.data() + record.offset, record.count));
    }
}

std::shared_ptr<const GraphicProductsSource::Columns> GraphicProductsSource::captureFrequency(
        int viewStage, const GraphicPreparationObservation::Handle& observation) {
    const GraphicPreparationObservation::Span span(observation, GraphicPreparationObservation::Phase::CaptureFrequency);
    const juce::ScopedLock columnsLock(visual.getColumnLock(
            viewStage >= ViewStages::PostFX ? VisualDsp::FXColType : VisualDsp::FreqColType));
    GraphicPreparationObservation::mark(observation, GraphicPreparationObservation::Phase::FrequencyColumnsAcquired);
    auto product = std::make_shared<Columns>();
    copyColumns(*product, visual.getFreqColumns(), viewStage);
    product->magnitude = settings.getGlobalSetting(AppSettings::MagnitudeDrawMode) != 0;
    product->phaseScale = visual.getPhaseScaleFactor();
    work.copiedSamples += product->samples.size();
    return product;
}

std::shared_ptr<const GraphicProductsSource::TimeColumns> GraphicProductsSource::captureTime(
        int viewStage, const GraphicPreparationObservation::Handle& observation) {
    const GraphicPreparationObservation::Span span(observation, GraphicPreparationObservation::Phase::CaptureTime);
    // Original Waveform3D lock selection; the calculation gate spans both products.
    const auto type = viewStage == ViewStages::PostFX ? VisualDsp::FXColType
            : viewStage == ViewStages::PreProcessing ? VisualDsp::TimeColType : VisualDsp::EnvColType;
    const juce::ScopedLock columnsLock(visual.getColumnLock(type));
    GraphicPreparationObservation::mark(observation, GraphicPreparationObservation::Phase::TimeColumnsAcquired);
    auto product = std::make_shared<TimeColumns>();
    copyColumns(*product, visual.getTimeColumns(), viewStage);
    product->detailReduced = repo.get<TimeRasterizer>("TimeRasterizer").isDetailReduced();
    work.timeCopiedSamples += product->samples.size();
    return product;
}

GraphicProductsSource::Publication GraphicProductsSource::capture(
        int viewStage, const GraphicPreparationObservation::Handle& observation) {
    auto time = captureTime(viewStage, observation);
    auto frequency = captureFrequency(viewStage, observation);
    const auto status = frequency->records.empty() ? Status::Empty : Status::Ready;
    frequencyModes = {};
    frequencyModes[frequency->magnitude ? 1 : 0] = frequency;
    ++work.publications;
    current = { status, std::move(frequency), std::move(time) };
    return current;
}

GraphicProductsSource::Publication GraphicProductsSource::selectDisplayMode(
        const GraphicPreparationObservation::Handle& observation) {
    if (settings.getGlobalSetting(AppSettings::DrawWave)) {
        return unavailable(Status::UnsupportedDrawWave);
    }
    if (current.columns == nullptr || current.timeColumns == nullptr) {
        return current;
    }
    if (preparedStage != settings.getGlobalSetting(AppSettings::ViewStage)
            || preparedAxis != morph.getPrimaryDimension() || preparedGeneration != library.getLoadGeneration()) {
        return unavailable(Status::Empty);
    }
    const bool magnitude = settings.getGlobalSetting(AppSettings::MagnitudeDrawMode) != 0;
    auto& selected = frequencyModes[magnitude ? 1 : 0];
    if (selected == nullptr) {
        selected = captureFrequency(preparedStage, observation);
    }
    if (current.columns != selected) {
        current.columns = selected;
        current.status = selected->records.empty() ? Status::Empty : Status::Ready;
        ++work.publications;
    }
    return current;
}

GraphicProductsSource::Publication GraphicProductsSource::unavailable(Status status) {
    preparedWidth = 0;
    frequencyModes = {};
    current = { status, {}, {} };
    return current;
}

GraphicProductsSource::Publication GraphicProductsSource::prepare(int width, const Request& request) {
    return prepareRound(width, request).publication;
}

void GraphicProductsSource::resetDocumentDetail() {
    effectsDetail.preUpdateHook(RestoreDetail);
}

GraphicProductsSource::Preparation GraphicProductsSource::prepareRound(
        int width, const Request& request, const GraphicPreparationObservation::Handle& observation) {
    const GraphicPreparationObservation::Span span(observation, GraphicPreparationObservation::Phase::Source);
    if (request.empty()) {
        return { current, {} };
    }
    const juce::ScopedLock audio(source.getLock());
    GraphicPreparationObservation::mark(observation, GraphicPreparationObservation::Phase::AudioAcquired);
    Request canonical = request;
    canonical.irSource.reset();
    canonical.irDetail.reset();
    std::optional<IrRawReceipt> receipt;
    IrModellerGraphicSource graphics(repo);
    if (request.irDetail) {
        const auto type = request.irDetail->reduced ? ReduceDetail : RestoreDetail;
        if (graphics.prepareRaw(request.irDetail->target, type)
                && firstStage(Refresh::Effects, settings.getGlobalSetting(AppSettings::ViewStage)) >= 0) {
            effectsDetail.preUpdateHook(type);
        }
    }
    if (request.irSource && graphics.prepareRaw(*request.irSource)) {
        receipt = IrRawReceipt { *request.irSource, ++work.irRawStages, graphics.preparedCurrent() };
        if (firstStage(Refresh::Effects, settings.getGlobalSetting(AppSettings::ViewStage)) >= 0) {
            canonical.add(Refresh::Effects);
        }
    }
    return { prepareCanonical(width, canonical, observation), receipt };
}

GraphicProductsSource::Publication GraphicProductsSource::prepareCanonical(
        int width, const Request& request, const GraphicPreparationObservation::Handle& observation) {
    const GraphicPreparationObservation::Span span(observation, GraphicPreparationObservation::Phase::Canonical);
    if (request.empty()) {
        return current;
    }
    const juce::ScopedLock calculation(visual.getCalculationLock());
    GraphicPreparationObservation::mark(observation, GraphicPreparationObservation::Phase::CalculationAcquired);
    if (request.preparationEmpty()) {
        return selectDisplayMode(observation);
    }
    const GuideCurveProvider::ScopedAccess access(&guides);
    GraphicPreparationObservation::mark(observation, GraphicPreparationObservation::Phase::GuidesAcquired);
    if (request.invalidEnvelope) {
        return unavailable(Status::SourceUnavailable);
    }
    if (settings.getGlobalSetting(AppSettings::DrawWave)) {
        return unavailable(Status::UnsupportedDrawWave);
    }
    if (width <= 1) {
        return unavailable(Status::Empty);
    }
    const int viewStage = settings.getGlobalSetting(AppSettings::ViewStage);
    const auto plan = planPreparation(request, width, viewStage);
    const auto status = validatePreparation(plan, viewStage);
    if (status != Status::Ready) {
        return unavailable(status);
    }
    bool canonicalContent = true;
    if (plan.all) {
        const auto active = repo.get<OscillatorLayerState>("OscillatorLayerState").availability();
        canonicalContent = active.time || (settings.getGlobalSetting(AppSettings::FilterEnabled) && active.magnitude);
        if (!canonicalContent && !request.authoredInputsRequired) {
            return unavailable(Status::Empty);
        }
        restoreInputs(width, observation);
    } else {
        rasterizeEnvelopes(plan, width, observation);
    }
    for (std::size_t group = 0; group < plan.guideEnvelopes.size(); ++group) {
        if (plan.guideEnvelopes[group]) {
            ++guideEnvelopeRevisions[group];
        }
    }
    if (!canonicalContent) {
        return unavailable(Status::Empty);
    }
    if (plan.firstStage < 0) {
        return request.displayMode ? selectDisplayMode(observation) : current;
    }
    prepareStages(width, viewStage, plan.firstStage, observation);
    if (plan.all) {
        preparedWidth = width;
        preparedStage = viewStage;
        preparedAxis = morph.getPrimaryDimension();
        preparedGeneration = library.getLoadGeneration();
    }
    return capture(viewStage, observation);
}

std::uint64_t GraphicProductsSource::guideEnvelopePreparationRevision(int group) const {
    return juce::isPositiveAndBelow(group, static_cast<int>(guideEnvelopeRevisions.size()))
            ? guideEnvelopeRevisions[static_cast<std::size_t>(group)] : 0;
}

GraphicProductsSource::Publication GraphicProductsSource::prepare(int width, Refresh kind) {
    Request request;
    request.add(kind);
    return prepare(width, request);
}

GraphicProductsSource::Publication GraphicProductsSource::prepareEnvelope(int width, int group) {
    Request request;
    request.addEnvelope(group);
    return prepare(width, request);
}

GraphicProductsSource::Publication GraphicProductsSource::prepareGuide(int width) {
    Request request;
    request.addGuide();
    return prepare(width, request);
}
