#include <utility>

#include <App/CycleLayerGroups.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Inter/MorphPositioner.h>
#include <Inter/PointHoverLink.h>
#include <UI/Presentation/SpectrumAuthoringPresentation.h>
#include <UI/Presentation/WaveformPresentation.h>

#include "SurfaceAuthoring.h"
#include "SpectrumPointSelection.h"
#include "TimePointEditor.h"
#include "SurfaceScalarSources.h"

namespace CycleQt {
namespace {

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

SurfacePointSelection::InteractionFacts interactionFacts(SingletonRepo& repo) {
    auto& audio = repo.get<SynthAudioSource>("SynthAudioSource");
    return { CollisionDetector::Time, [&audio] { audio.enablementChanged(); } };
}

void adoptSurfaceSource(SurfacePointSelection& selection, VertexScalarSource source) {
    SurfacePointSelection::InputPreparation preparation {
        [prepare = source.prepare](bool) { return prepare && prepare(false).prepared; }, source.detail
    };
    selection.adopt(std::move(source), std::move(preparation));
}

}

SurfaceAuthoring::SurfaceAuthoring(SingletonRepo& repo, SessionHistory& history, TimePointEditor& time,
        SpectrumPointSelection& spectrum, std::function<void(unsigned)> repaint,
        std::function<void()> selectionChanged,
        std::function<void(const MeshLibrary::LayerTarget&, bool, bool, GraphicRefreshRoute)> edited) :
        m_library        (repo.get<MeshLibrary>("MeshLibrary"))
    ,   m_positioner     (repo.getMorphPosition())
    ,   m_settings       (repo.get<Settings>("Settings"))
    ,   m_time           (time)
    ,   m_spectrum       (spectrum)
    ,   m_timeSource     (repo)
    ,   m_spectrumSource (repo)
    ,   m_waveform       (repo, [this](const auto& target, const auto* mesh) {
            return m_timeSource.isPreparedBinding(target, mesh);
        })
    ,   m_spectral       (repo, [this](const auto& target, const auto* mesh) {
            return m_spectrumSource.isPreparedBinding(target, mesh);
        })
    ,   m_timeSelection  (repo, history, m_waveform, [this] { return m_time.storageView(); },
            [this] { m_time.refreshLinkedSelection(); }, [this] { selected(Panel::Waveform); },
            [this](Vertex* point) { return m_time.captureCoordinateTarget(point); },
            [this](bool opposite) { return prepareLocal(Panel::Waveform, opposite); }, edited,
            topologyHooks(Panel::Waveform), interactionFacts(repo))
    ,   m_spectrumSelection (repo, history, m_spectral, [this] { return m_spectrum.storageView(); },
            [this] { m_spectrum.refreshLinkedSelection(); }, [this] { selected(Panel::Spectrum); },
            [this](Vertex* point) { return m_spectrum.captureCoordinateTarget(point); },
            [this](bool opposite) { return prepareLocal(Panel::Spectrum, opposite); }, std::move(edited),
            topologyHooks(Panel::Spectrum), interactionFacts(repo))
    ,   m_repaint        (std::move(repaint))
    ,   m_selectionChanged (std::move(selectionChanged)) {
}

SurfaceAuthoring::~SurfaceAuthoring() { *m_alive = false; }

SurfacePointSelection::TopologyHooks SurfaceAuthoring::topologyHooks(Panel panel) {
    const auto alive = m_alive;
    SurfacePointSelection::TopologyHooks hooks;
    hooks.before = [this, alive, panel](const auto& binding, bool) {
        const bool accepted = *alive && (panel == Panel::Waveform
                ? m_time.beginExternalTopology(binding) : m_spectrum.beginExternalTopology(binding));
        return MeshPointMembership::Preparation { accepted, true };
    };
    hooks.stored = [this, alive, panel](const auto& binding) {
        if (*alive) {
            if (panel == Panel::Waveform) {
                m_time.externalTopologyStored(binding);
            } else {
                m_spectrum.externalTopologyStored(binding);
            }
        }
    };
    hooks.detaching = [this, alive, panel](const auto& binding, const auto& cubes, const auto& vertices) {
        if (*alive) {
            if (panel == Panel::Waveform) {
                m_time.retireExternalCubes(binding, cubes);
            } else {
                m_spectrum.retireExternalCubes(binding, cubes);
            }
            detaching(binding.target, cubes, vertices);
        }
    };
    hooks.candidate = [this, alive, panel](const auto& binding) -> std::optional<SurfaceTopology::Candidate> {
        return *alive ? constructionSource(panel, binding) : std::nullopt;
    };
    return hooks;
}

std::optional<SurfaceTopology::Candidate> SurfaceAuthoring::constructionSource(
        Panel panel, const MeshPointMembership::Binding& binding) const {
    if (panel == Panel::Waveform) {
        if (!m_timeSource.isPreparedBinding(binding.target, binding.mesh)) {
            return std::nullopt;
        }
        const auto raw = m_timeSource.preparedCurrent();
        // C1 Waveform3D and its opposite share this same TimeRasterizer role.
        return SurfaceTopology::Candidate { raw.snapshot, raw.snapshot.intercepts().size() };
    }
    if (!m_spectrumSource.isPreparedBinding(binding.target, binding.mesh)) {
        return std::nullopt;
    }
    const auto raw = m_spectrumSource.preparedCurrent();
    // Both original spectral views share the selected Spect/Phase role.
    return SurfaceTopology::Candidate { raw.snapshot, raw.snapshot.intercepts().size() };
}

SurfacePointSelection& SurfaceAuthoring::selectionOwner(Panel panel) {
    return panel == Panel::Waveform ? m_timeSelection : m_spectrumSelection;
}

const SurfacePointSelection& SurfaceAuthoring::selection(Panel panel) const {
    return panel == Panel::Waveform ? m_timeSelection : m_spectrumSelection;
}

void SurfaceAuthoring::observe(VertexScalarContext::Observer observer) {
    m_timeSelection.observe(observer);
    m_spectrumSelection.observe(std::move(observer));
}

void SurfaceAuthoring::selected(Panel panel) {
    const auto alive = m_alive;
    const auto callback = m_selectionChanged;
    publish(surfaceRepaint(panel) | (panel == Panel::Waveform ? WaveformCurve : SpectrumCurve));
    if (*alive && callback) {
        callback();
    }
}

MeshSurfaceOverlay& SurfaceAuthoring::overlay(Panel panel) {
    return panel == Panel::Waveform ? m_waveform : m_spectral;
}

const MeshSurfaceOverlay& SurfaceAuthoring::overlay(Panel panel) const {
    return panel == Panel::Waveform ? m_waveform : m_spectral;
}

unsigned SurfaceAuthoring::surfaceRepaint(Panel panel) {
    return panel == Panel::Waveform ? WaveformSurface : SpectrumSurface;
}

void SurfaceAuthoring::publish(unsigned repaint) {
    const auto notify = m_repaint;
    if (notify) {
        notify(repaint);
    }
}

SurfacePointSelection::Source SurfaceAuthoring::timeSelectionSource() const {
    return SurfaceScalarSources::time(m_timeSource, m_waveform.target(),
            const_cast<Mesh*>(m_waveform.mesh()), m_settings);
}

SurfacePointSelection::Source SurfaceAuthoring::spectrumSelectionSource(
        const SpectrumGraphicSource::Publication& raw) const {
    return SurfaceScalarSources::spectrum(m_spectrumSource, raw,
            const_cast<Mesh*>(m_spectral.mesh()), m_settings);
}

MeshSurfaceOverlay::Facts SurfaceAuthoring::facts(const MeshLibrary::LayerTarget& target, int primary, bool wraps,
                                                juce::Range<float> phaseLimits, bool scratchApplicable) const {
    MeshSurfaceOverlay::Facts result;
    result.target = target;
    result.mesh = m_library.getEffectiveMesh(target.group);
    result.dimensions = Dimensions(primary, Vertex::Phase);
    for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        if (dimension != primary) {
            result.dimensions.hidden.push_back(dimension);
        }
    }
    result.wraps = wraps;
    result.phaseLimits = phaseLimits;
    result.paths.primaryDimension = primary;
    result.paths.path.xDimension = primary;
    result.paths.path.yDimension = Vertex::Phase;
    result.paths.path.morph = m_positioner.getMorphPosition();
    const auto* properties = m_library.getCurrentProps(target.group);
    result.scratch = { properties != nullptr ? std::optional<int>(properties->scratchChan) : std::nullopt,
                       scratchApplicable };
    return result;
}

bool SurfaceAuthoring::prepareTime(TimeGraphicSource::Status status) {
    const auto alive = m_alive;
    const bool ready = status == TimeGraphicSource::Status::Ready || status == TimeGraphicSource::Status::Empty;
    bool prepared = false;
    if (ready) {
        const auto raw = m_timeSource.preparedCurrent();
        prepared = m_waveform.prepare(facts(m_library.currentLayerTarget(LayerGroups::GroupTime), raw.primaryAxis,
                raw.snapshot.wrapsVertices(), { 0.f, TimeGraphicSource::authoringPhaseMaximum },
                WaveformPresentation::scratchApplicable(m_settings.getGlobalSettingValue(AppSettings::ViewStage))));
        if (prepared) {
            adoptSurfaceSource(m_timeSelection, timeSelectionSource());
        }
    } else {
        m_timeSelection.retire();
        m_waveform.retire();
    }
    if (*alive) {
        publish(WaveformSurface);
    }
    return prepared;
}

bool SurfaceAuthoring::prepareSpectrum(const SpectrumGraphicSource::Publication& raw) {
    const auto alive = m_alive;
    const bool ready = raw.status == SpectrumGraphicSource::Status::Ready
            || raw.status == SpectrumGraphicSource::Status::Empty;
    bool prepared = false;
    if (ready) {
        prepared = m_spectral.prepare(facts(raw.target, raw.primaryAxis, raw.snapshot.wrapsVertices(),
                { raw.frequencyMinimum, raw.frequencyMaximum }, SpectrumAuthoringPresentation::scratchApplicable(
                        m_settings.getGlobalSettingValue(AppSettings::ViewStage))));
        if (prepared) {
            adoptSurfaceSource(m_spectrumSelection, spectrumSelectionSource(raw));
        }
    } else {
        m_spectrumSelection.retire();
        m_spectral.retire();
    }
    if (*alive) {
        publish(SpectrumSurface);
    }
    return prepared;
}

void SurfaceAuthoring::awaitPrepared(Panel panel) { overlay(panel).awaitPrepared(); }
void SurfaceAuthoring::resumePrepared(Panel panel) {
    overlay(panel).resumePrepared();
    selectionOwner(panel).membershipPublished();
}

void SurfaceAuthoring::refreshSelection(Panel panel) {
    auto& selected = overlay(panel);
    const auto before = selected.product().selectionRevision;
    selected.refreshSelection();
    if (selected.product().selectionRevision != before) {
        publish(surfaceRepaint(panel));
    }
}

void SurfaceAuthoring::selectionChanged(const MeshLibrary::LayerTarget& target) {
    const auto alive = m_alive;
    for (const auto panel : { Panel::Waveform, Panel::Spectrum }) {
        if (sameTarget(overlay(panel).target(), target)) {
            selectionOwner(panel).selectionChanged();
            publish(surfaceRepaint(panel));
            if (!*alive) {
                return;
            }
        }
    }
}

void SurfaceAuthoring::retire() {
    m_timeSelection.retire();
    m_spectrumSelection.retire();
    m_waveform.retire();
    m_spectral.retire();
}

void SurfaceAuthoring::retire(Panel panel) {
    selectionOwner(panel).retire();
    overlay(panel).retire();
}

void SurfaceAuthoring::retireBinding(const MeshLibrary::LayerTarget& target) {
    for (const auto panel : { Panel::Waveform, Panel::Spectrum }) {
        if (sameTarget(overlay(panel).target(), target)) {
            selectionOwner(panel).retire();
        }
    }
    m_waveform.retireBinding(target);
    m_spectral.retireBinding(target);
}

void SurfaceAuthoring::retireGroup(int group) {
    for (const auto panel : { Panel::Waveform, Panel::Spectrum }) {
        if (overlay(panel).target().group == group) {
            selectionOwner(panel).retire();
        }
    }
    m_waveform.retireGroup(group);
    m_spectral.retireGroup(group);
}

void SurfaceAuthoring::effectiveMeshChanged(int group, const Mesh* successor) {
    for (const auto panel : { Panel::Waveform, Panel::Spectrum }) {
        if (overlay(panel).target().group == group && overlay(panel).mesh() != successor) {
            selectionOwner(panel).retire();
        }
    }
    m_waveform.retireReplaced(group, successor);
    m_spectral.retireReplaced(group, successor);
}

SurfaceAuthoring::Product SurfaceAuthoring::product(Panel panel) const {
    const auto& surface = overlay(panel);
    auto prepared = surface.product();
    auto& retained = panel == Panel::Waveform ? m_waveformOpposite : m_spectralOpposite;
    const auto current = panel == Panel::Waveform ? m_time.hoverView() : m_spectrum.hoverView();
    const bool linked = surface.mesh() != nullptr && current.expectedMesh == surface.mesh()
            && sameTarget(current.target, surface.target());
    if (!linked || !prepared.paths) {
        retained = {};
    } else {
        if (retained.paths != prepared.paths) {
            retained = { prepared.paths, -1 };
        }
        // Pending preparation retires hit admission, while the owning paths and
        // their last certified emphasis remain the same visible product.
        if (current.valid) {
            retained.cubeIndex = current.cubeIndex;
        }
    }
    return { std::move(prepared), selection(panel).selectionOverlay(), retained.cubeIndex,
             selection(panel).membershipPending() };
}

std::uint64_t SurfaceAuthoring::press(Panel panel, const PointInteractionContext& context,
                                    const std::function<void(std::uint64_t)>& accepted) {
    return selectionOwner(panel).press(context, accepted);
}

bool SurfaceAuthoring::release(Panel panel, const PointInteractionContext& context, std::uint64_t token) {
    return selectionOwner(panel).release(context, token);
}

bool SurfaceAuthoring::move(Panel panel, const PointInteractionContext& context, std::uint64_t token) {
    return selectionOwner(panel).move(context, token);
}

bool SurfaceAuthoring::finishInput() {
    const auto alive = m_alive;
    for (const auto panel : { Panel::Waveform, Panel::Spectrum }) {
        if (!selectionOwner(panel).finishInput() || !*alive) {
            return false;
        }
    }
    return true;
}

void SurfaceAuthoring::flushPending(Panel panel) { selectionOwner(panel).flushPending(); }
bool SurfaceAuthoring::eraseSelected(Panel panel) { return selectionOwner(panel).eraseSelected(); }
bool SurfaceAuthoring::connectSelected(Panel panel) { return selectionOwner(panel).connectSelected(); }
bool SurfaceAuthoring::extrudeSelected(Panel panel) { return selectionOwner(panel).extrudeSelected(); }

bool SurfaceAuthoring::prepareReplay() {
    const auto alive = m_alive;
    const bool time = m_timeSelection.prepareReplay();
    if (!*alive) {
        return time;
    }
    return m_spectrumSelection.prepareReplay() || time;
}

bool SurfaceAuthoring::prepareLocal(Panel panel, bool opposite) {
    if (panel == Panel::Waveform) {
        if (!m_time.retainCoordinatePreparation()) {
            return false;
        }
        const auto raw = m_timeSource.preparedCurrent();
        if (opposite) {
            m_time.refresh(raw.status);
            return true;
        }
        return m_waveform.prepare(facts(m_library.currentLayerTarget(LayerGroups::GroupTime),
                raw.primaryAxis, raw.snapshot.wrapsVertices(),
                { 0.f, TimeGraphicSource::authoringPhaseMaximum }, WaveformPresentation::scratchApplicable(
                        m_settings.getGlobalSettingValue(AppSettings::ViewStage))));
    }
    if (!m_spectrum.retainCoordinatePreparation()) {
        return false;
    }
    const auto raw = m_spectrumSource.preparedCurrent();
    if (opposite) {
        m_spectrum.adoptPrepared({ raw });
        return true;
    }
    return m_spectral.prepare(facts(raw.target, raw.primaryAxis, raw.snapshot.wrapsVertices(),
            { raw.frequencyMinimum, raw.frequencyMaximum }, SpectrumAuthoringPresentation::scratchApplicable(
                    m_settings.getGlobalSettingValue(AppSettings::ViewStage))));
}

bool SurfaceAuthoring::prepareCurveOpposite(Panel panel) {
    const auto alive = m_alive;
    const bool prepared = prepareLocal(panel, false);
    if (*alive && prepared) {
        publish(surfaceRepaint(panel));
    }
    return *alive && prepared;
}

void SurfaceAuthoring::previewPointer(Panel panel, const PointInteractionContext& context, bool hovering) {
    selectionOwner(panel).previewPointer(context, hovering);
}

std::optional<AxeOverlayPresentation::Line> SurfaceAuthoring::axePreview(Panel panel) const {
    return selection(panel).axePreview();
}

float SurfaceAuthoring::axeRadius(Panel panel) const { return selection(panel).axeRadius(); }

std::optional<float> SurfaceAuthoring::wheelAxe(Panel panel, float deltaY, bool smooth, bool shift, bool command) {
    return selectionOwner(panel).wheelAxe(deltaY, smooth, shift, command);
}

void SurfaceAuthoring::finish(Panel panel, std::uint64_t token) { selectionOwner(panel).finish(token); }
bool SurfaceAuthoring::ownsInput(Panel panel, std::uint64_t token) const { return selection(panel).ownsInput(token); }

void SurfaceAuthoring::viewChanged(Panel panel, const PointInteractionContext& context) {
    selectionOwner(panel).viewChanged(context);
}

void SurfaceAuthoring::beforeTopology(const MeshLibrary::LayerTarget& target) {
    for (const auto panel : { Panel::Waveform, Panel::Spectrum }) {
        if (sameTarget(overlay(panel).target(), target)) {
            selectionOwner(panel).beforeTopology();
        }
    }
}

void SurfaceAuthoring::detaching(const MeshLibrary::LayerTarget& target,
        const std::vector<VertCube*>& cubes, const std::vector<Vertex*>& vertices) {
    for (const auto panel : { Panel::Waveform, Panel::Spectrum }) {
        if (sameTarget(overlay(panel).target(), target)) {
            selectionOwner(panel).detaching(cubes, vertices);
        }
    }
}

MeshSurfaceOverlay::Counts SurfaceAuthoring::operationCounts(Panel panel) const {
    return overlay(panel).operationCounts();
}

void SurfaceAuthoring::setCurveView(Panel panel, const MeshSelectionGeometry::Viewport& view) {
    (panel == Panel::Waveform ? m_timeView : m_spectrumView) = view;
}

void SurfaceAuthoring::setSurfaceView(Panel panel, const MeshSelectionGeometry::Viewport& view) {
    overlay(panel).setView(view);
}

bool SurfaceAuthoring::hoverCurve(Panel panel, const PointInteractionContext& context) {
    setCurveView(panel, { context.bounds, context.zoom, context.bounds.width, context.bounds.height });
    const bool changed = panel == Panel::Waveform ? m_time.hover(context) : m_spectrum.hover(context);
    linkCurve(panel, changed);
    publish(surfaceRepaint(panel));
    return changed;
}

void SurfaceAuthoring::linkCurve(Panel panel, bool changed) {
    const auto current = panel == Panel::Waveform ? m_time.hoverView() : m_spectrum.hoverView();
    auto& surface = overlay(panel);
    if (!current.valid || current.expectedMesh != surface.mesh() || !sameTarget(current.target, surface.target())) {
        return;
    }
    const auto pointer = PointHoverLink::oppositePointer(PointHoverLink::Direction::CurveToSurface, changed,
            m_settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) != 0,
            current.pointer, surface.pointer(), m_positioner.getValue(m_positioner.getPrimaryDimension()));
    if (pointer) {
        surface.locateLinked(*pointer);
    }
}

bool SurfaceAuthoring::hoverSurface(Panel panel, const PointInteractionContext& context) {
    const auto result = overlay(panel).hover(context);
    selectionOwner(panel).hover(context);
    const bool linked = result.accepted && linkSurface(panel, result.changed);
    const unsigned curve = panel == Panel::Waveform ? WaveformCurve : SpectrumCurve;
    publish(surfaceRepaint(panel) | (linked ? curve : 0u));
    return result.accepted;
}

bool SurfaceAuthoring::linkSurface(Panel panel, bool changed) {
    const auto current = panel == Panel::Waveform ? m_time.hoverView() : m_spectrum.hoverView();
    const auto& surface = overlay(panel);
    const auto& view = panel == Panel::Waveform ? m_timeView : m_spectrumView;
    if (!view || !current.valid || current.expectedMesh != surface.mesh()
            || !sameTarget(current.target, surface.target())) {
        return false;
    }
    const auto pointer = PointHoverLink::oppositePointer(PointHoverLink::Direction::SurfaceToCurve, changed,
            m_settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) != 0,
            surface.pointer(), current.pointer, m_positioner.getValue(m_positioner.getPrimaryDimension()));
    if (!pointer) {
        return false;
    }
    if (panel == Panel::Waveform) {
        m_time.locateLinked(*pointer, *view);
    } else {
        m_spectrum.locateLinked(*pointer, *view);
    }
    return true;
}

void SurfaceAuthoring::leaveSurface(Panel panel) {
    overlay(panel).leave();
    selectionOwner(panel).leave();
    publish(surfaceRepaint(panel));
}

bool SurfaceAuthoring::hasScratchDependency(Panel panel) const { return overlay(panel).hasScratchDependency(); }
bool SurfaceAuthoring::envelopeAffectsPaths(Panel panel, int group) const { return overlay(panel).envelopeAffectsPaths(group); }
bool SurfaceAuthoring::guideAffectsPaths(Panel panel, int channel) const { return overlay(panel).guideAffectsPaths(channel); }

}
