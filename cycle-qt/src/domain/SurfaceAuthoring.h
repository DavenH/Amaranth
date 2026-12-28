#pragma once

#include <functional>
#include <memory>
#include <optional>

#include <App/SpectrumGraphicSource.h>
#include <App/TimeGraphicSource.h>

#include "MeshSurfaceOverlay.h"
#include "SurfacePointSelection.h"

namespace CycleQt {

class SpectrumPointSelection;
class TimePointEditor;

// Composes authored surface selection with the existing curve owners. Producer
// settlement admits paint; shared cores retain input and inspector behavior.
class SurfaceAuthoring final {
public:
    enum class Panel { Waveform, Spectrum };
    enum Repaint : unsigned {
        WaveformSurface = 1,
        SpectrumSurface = 2,
        WaveformCurve = 4,
        SpectrumCurve = 8
    };

    struct Product {
        MeshSurfaceOverlay::Product overlay;
        SelectionOverlayPresentation::State selection;
        int oppositeCube { -1 };
        bool membershipPending {};
    };

    SurfaceAuthoring(SingletonRepo& repo, SessionHistory& history, TimePointEditor& time,
                     SpectrumPointSelection& spectrum, std::function<void(unsigned)> repaint,
                     std::function<void()> selectionChanged,
                     std::function<void(const MeshLibrary::LayerTarget&, bool, bool, GraphicRefreshRoute)> edited);
    ~SurfaceAuthoring();

    bool prepareTime(TimeGraphicSource::Status status);
    bool prepareSpectrum(const SpectrumGraphicSource::Publication& publication);
    bool prepareCurveOpposite(Panel panel);
    void awaitPrepared(Panel panel);
    void resumePrepared(Panel panel);
    void refreshSelection(Panel panel);
    void selectionChanged(const MeshLibrary::LayerTarget& target);
    void observe(VertexScalarContext::Observer observer);
    std::uint64_t press(Panel panel, const PointInteractionContext& context,
                        const std::function<void(std::uint64_t)>& accepted = {});
    bool release(Panel panel, const PointInteractionContext& context, std::uint64_t token);
    bool move(Panel panel, const PointInteractionContext& context, std::uint64_t token);
    bool finishInput();
    void flushPending(Panel panel);
    bool prepareReplay();
    bool eraseSelected(Panel panel);
    bool connectSelected(Panel panel);
    bool extrudeSelected(Panel panel);
    void finish(Panel panel, std::uint64_t token);
    bool ownsInput(Panel panel, std::uint64_t token) const;
    void viewChanged(Panel panel, const PointInteractionContext& context);
    void beforeTopology(const MeshLibrary::LayerTarget& target);
    void detaching(const MeshLibrary::LayerTarget& target, const std::vector<VertCube*>& cubes,
                   const std::vector<Vertex*>& vertices);
    const SurfacePointSelection& selection(Panel panel) const;
    void retire();
    void retire(Panel panel);
    void retireBinding(const MeshLibrary::LayerTarget& target);
    void retireGroup(int group);
    void effectiveMeshChanged(int group, const Mesh* successor);
    Product product(Panel panel) const;
    MeshSurfaceOverlay::Counts operationCounts(Panel panel) const;
    bool hoverCurve(Panel panel, const PointInteractionContext& context);
    bool hoverSurface(Panel panel, const PointInteractionContext& context);
    void leaveSurface(Panel panel);
    void previewPointer(Panel panel, const PointInteractionContext& context, bool hovering = false);
    std::optional<AxeOverlayPresentation::Line> axePreview(Panel panel) const;
    float axeRadius(Panel panel) const;
    std::optional<float> wheelAxe(Panel panel, float deltaY, bool smooth, bool shift, bool command);
    void setCurveView(Panel panel, const MeshSelectionGeometry::Viewport& view);
    void setSurfaceView(Panel panel, const MeshSelectionGeometry::Viewport& view);
    bool hasScratchDependency(Panel panel) const;
    bool envelopeAffectsPaths(Panel panel, int group) const;
    bool guideAffectsPaths(Panel panel, int channel) const;

private:
    struct RetainedOpposite {
        std::shared_ptr<const SurfaceOverlayPresentation::Prepared> paths;
        int cubeIndex { -1 };
    };

    MeshSurfaceOverlay& overlay(Panel panel);
    const MeshSurfaceOverlay& overlay(Panel panel) const;
    SurfacePointSelection& selectionOwner(Panel panel);
    SurfacePointSelection::TopologyHooks topologyHooks(Panel panel);
    std::optional<SurfaceTopology::Candidate> constructionSource(
            Panel panel, const MeshPointMembership::Binding& binding) const;
    SurfacePointSelection::Source timeSelectionSource() const;
    SurfacePointSelection::Source spectrumSelectionSource(const SpectrumGraphicSource::Publication& raw) const;
    void selected(Panel panel);
    bool prepareLocal(Panel panel, bool opposite);
    MeshSurfaceOverlay::Facts facts(const MeshLibrary::LayerTarget& target, int primary, bool wraps,
                                   juce::Range<float> phaseLimits, bool scratchApplicable) const;
    void linkCurve(Panel panel, bool changed);
    bool linkSurface(Panel panel, bool changed);
    void publish(unsigned repaint);
    static unsigned surfaceRepaint(Panel panel);

    MeshLibrary& m_library;
    MorphPositioner& m_positioner;
    Settings& m_settings;
    TimePointEditor& m_time;
    SpectrumPointSelection& m_spectrum;
    TimeGraphicSource m_timeSource;
    SpectrumGraphicSource m_spectrumSource;
    std::shared_ptr<bool> m_alive { std::make_shared<bool>(true) };
    MeshSurfaceOverlay m_waveform;
    MeshSurfaceOverlay m_spectral;
    SurfacePointSelection m_timeSelection;
    SurfacePointSelection m_spectrumSelection;
    mutable RetainedOpposite m_waveformOpposite;
    mutable RetainedOpposite m_spectralOpposite;
    std::optional<MeshSelectionGeometry::Viewport> m_timeView;
    std::optional<MeshSelectionGeometry::Viewport> m_spectrumView;
    std::function<void(unsigned)> m_repaint;
    std::function<void()> m_selectionChanged;
};

}
