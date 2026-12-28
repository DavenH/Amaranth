#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/Effects/Equalizer.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>
#include <UI/Panels/Texture.h>

#include "Support/CycleTestHarness.h"
#include "../CycleMeshLibraryConfig.h"
#include "../GraphicProductsSource.h"
#include "../GuideCurveGraphicSource.h"
#include "../TimeGraphicSource.h"
#include "../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../../Inter/WaveformInter2D.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform2D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../Updating/VisualDspUpdater.h"
#include "../../Util/CycleEnums.h"

namespace {

using Values = std::array<float, Vertex::numElements>;

struct TextureAccess : Panel {
    static auto member() { return &TextureAccess::grabTex; }
};

struct SelectionTexture {
    explicit SelectionTexture(Panel& panel) :
            panel    (panel)
        ,   previous (panel.*TextureAccess::member()) {
        if (previous == nullptr) {
            panel.*TextureAccess::member() = &texture;
        }
    }
    ~SelectionTexture() {
        if (panel.*TextureAccess::member() == &texture) {
            panel.*TextureAccess::member() = previous;
        }
    }
    Texture texture;
    Panel& panel;
    Texture* previous;
};

struct Updates final : Updateable::Listener {
    void preUpdateHook(int type) override { events += type == Update || type == ReduceDetail || type == RestoreDetail; }
    std::uint64_t events {};
};

struct Surface {
    Panel& panel;
    Interactor& input;
    juce::Component& canvas;

    juce::Point<int> pixel(float x, float y) const {
        return { juce::roundToInt(panel.sx(x)), juce::roundToInt(panel.sy(y)) };
    }
};

juce::MouseEvent pointer(Surface& surface, juce::Point<int> position,
                         juce::Point<int> start, int buttons = 0, int keys = 0) {
    return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(),
             juce::ModifierKeys(buttons | keys), 1.f, 0.f, 0.f, 0.f, 0.f,
             &surface.canvas, &surface.canvas, juce::Time(1), start.toFloat(), juce::Time(1), 1,
             buttons != 0 && position != start };
}

struct Fixture {
    Fixture() :
            repo      (harness.getRepo())
        ,   timePanel (repo.get<Waveform2D>("Waveform2D"))
        ,   timeInput (repo.get<WaveformInter2D>("WaveformInter2D"))
        ,   guide     (repo.get<GuideCurvePanel>("GuideCurvePanel")) {
        CycleMeshLibraryConfig::configure(repo.get<MeshLibrary>("MeshLibrary"));
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
            REQUIRE(repo.get<Document>("Document").open(
                    juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
            auto& library = repo.get<MeshLibrary>("MeshLibrary");
            library.setCurrentIndex(LayerGroups::GroupTime, 0);
            library.setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
            auto& settings = repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::Tool) = Tools::Selector;
            settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
            settings.getGlobalSetting(AppSettings::SnapMode) = 0;
            settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = 1;
            settings.getGlobalSetting(AppSettings::DrawWave) = 0;
            settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
            for (const int link : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
                settings.getGlobalSetting(link) = 1;
            }
            timePanel.getComponent()->setSize(600, 260);
            guide.Panel::getComponent()->setSize(600, 260);
            auto& timeSurface = repo.get<Waveform3D>("Waveform3D");
            timeSurface.Panel::getComponent()->setSize(64, 260);
            repo.get<Spectrum3D>("Spectrum3D").Panel::getComponent()->setSize(64, 260);
            timePanel.getZoomPanel()->rect = ZoomRect(0.f, 0.f, 1.f, 1.f);
            repo.get<SynthAudioSource>("SynthAudioSource").getEqualizer().parameters().setEnabled(false);
            guide.layerChanged();
            guide.rasterizeAllTables();
            repo.get<TimeRasterizer>("TimeRasterizer").setNoiseSeed(713);
            REQUIRE(GraphicProductsSource(repo).prepare(timeSurface.getWindowWidthPixels()).status
                    == GraphicProductsSource::Status::Ready);
            REQUIRE(TimeGraphicSource(repo).prepareCrossSection().status == TimeGraphicSource::Status::Ready);
            timeInput.performUpdate(Update);
        }
        repo.get<Updater>("Updater").setThrottling(false, 0);
        timeInput.clearSelectedAndCurrent();
        guide.clearSelectedAndCurrent();
        timeTexture = std::make_unique<SelectionTexture>(timePanel);
        guideTexture = std::make_unique<SelectionTexture>(guide);
        timeInput.AsyncUIUpdater::handleUpdateNowIfNeeded();
        guide.AsyncUIUpdater::handleUpdateNowIfNeeded();
        repo.get<TimeRasterizer>("TimeRasterizer").addListener(&rawTime);
        repo.get<GuideCurveGraphicSource>("GuideCurveGraphicSource").rasterizer().addListener(&rawGuide);
        repo.get<VisualDspUpdater>("VisualDspUpdater").getTimeProcessor()->addListener(&canonical);
    }

    Surface time() { return { timePanel, timeInput, *timePanel.getComponent() }; }
    Surface guideSurface() { return { guide, guide, *guide.Panel::getComponent() }; }
    std::array<std::uint64_t, 10> counts() const {
        const auto& source = repo.get<GuideCurveGraphicSource>("GuideCurveGraphicSource");
        const auto& runtime = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        const auto mesh = MeshOperationDiagnostics::counts();
        return { rawTime.events, rawGuide.events, canonical.events, source.counts().singleTables,
                 runtime.preparationCount(), runtime.waveformPreparationCount(), mesh.deepMeshCopies,
                 mesh.vertexCopies, mesh.jsonWrites, mesh.xmlWrites };
    }

    Updates rawTime;
    Updates rawGuide;
    Updates canonical;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    Waveform2D& timePanel;
    WaveformInter2D& timeInput;
    GuideCurvePanel& guide;
    std::unique_ptr<SelectionTexture> timeTexture;
    std::unique_ptr<SelectionTexture> guideTexture;
};

std::vector<Values> values(Surface& surface) {
    const auto& vertices = surface.input.getMesh()->getVerts();
    std::vector<Values> result(vertices.size());
    for (std::size_t index = 0; index < vertices.size(); ++index) {
        std::memcpy(result[index].data(), vertices[index]->values, sizeof(Values));
    }
    return result;
}

void click(Surface& surface, juce::Point<int> position, int keys) {
    surface.input.mouseMove(pointer(surface, position, position));
    surface.input.mouseDown(pointer(surface, position, position, juce::ModifierKeys::leftButtonModifier, keys));
    REQUIRE(surface.input.state.actionState == PanelState::ClickSelecting);
    surface.input.mouseUp(pointer(surface, position, position));
}

std::array<double, 2> horizontalRange(Panel& panel) {
    auto* bar = dynamic_cast<juce::ScrollBar*>(panel.getZoomPanel()->getComponent(true));
    REQUIRE(bar != nullptr);
    return { bar->getCurrentRangeStart(), bar->getCurrentRangeSize() };
}

// V1: group/action/handle; current/last/start world XY; viewport; all eight zoom
// fields; final rect/corners/grip; logical vertex IDs; all vertex values; raw Y;
// operation counts; dirty/undo/redo. No zoom or projection recipe is copied here.
void evidence(Fixture& fixture, Surface& surface, const juce::String& name) {
    INFO(name);
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    bytes.writeInt(surface.input.layerType);
    bytes.writeInt(surface.input.state.actionState);
    bytes.writeInt(surface.input.state.values[PanelState::HighlitCorner]);
    for (const auto* point : { &surface.input.state.currentMouse, &surface.input.state.lastMouse, &surface.input.state.start }) {
        bytes.writeFloat(point->x);
        bytes.writeFloat(point->y);
    }
    const auto bounds = surface.panel.getViewportBounds();
    for (const int value : { bounds.width, bounds.height, bounds.paddingLeft, bounds.paddingRight, bounds.verticalPadding }) {
        bytes.writeInt(value);
    }
    const auto zoom = surface.panel.getZoomPanel()->rect;
    for (const float value : { zoom.x, zoom.y, zoom.w, zoom.h, zoom.xMinimum, zoom.xMaximum, zoom.yMinimum, zoom.yMaximum }) {
        bytes.writeFloat(value);
    }
    const auto box = surface.input.finalSelection;
    for (const int value : { box.getX(), box.getY(), box.getWidth(), box.getHeight() }) {
        bytes.writeInt(value);
    }
    bytes.writeInt(int(surface.input.selectionCorners.size()));
    for (const auto& corner : surface.input.selectionCorners) {
        bytes.writeFloat(corner.x);
        bytes.writeFloat(corner.y);
    }
    const auto grip = (surface.panel.*TextureAccess::member())->rect;
    for (const float value : { grip.getX(), grip.getY(), grip.getWidth(), grip.getHeight() }) {
        bytes.writeFloat(value);
    }
    const auto& vertices = surface.input.getMesh()->getVerts();
    bytes.writeInt(int(surface.input.getSelected().size()));
    for (auto* selected : surface.input.getSelected()) {
        bytes.writeInt(int(std::find(vertices.begin(), vertices.end(), selected) - vertices.begin()));
    }
    bytes.writeInt(int(vertices.size()));
    for (const auto* vertex : vertices) {
        for (const float value : vertex->values) {
            bytes.writeFloat(value);
        }
    }
    const auto prepared = surface.input.rasterizerSnapshot();
    const auto waveform = prepared.waveY();
    bytes.writeInt(waveform.size());
    for (int sample = 0; sample < waveform.size(); ++sample) {
        bytes.writeFloat(waveform[sample]);
    }
    for (const auto count : fixture.counts()) {
        bytes.writeInt64(static_cast<juce::int64>(count));
    }
    auto& watcher = fixture.repo.get<EditWatcher>("EditWatcher");
    bytes.writeBool(watcher.getHaveEdited());
    bytes.writeBool(watcher.getUndoManager().canUndo());
    bytes.writeBool(watcher.getUndoManager().canRedo());
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_MIDDLE_ZOOM_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock previous;
        REQUIRE(juce::File(original).getChildFile(name + ".bin").loadFileAsData(previous));
        REQUIRE(previous.getSize() == bytes.getDataSize());
        REQUIRE(std::memcmp(previous.getData(), bytes.getData(), previous.getSize()) == 0);
    }
    std::cout << "MiddleZoomTrace " << name << " zoom=" << zoom.x << ',' << zoom.y << ',' << zoom.w << ',' << zoom.h
              << " world=" << surface.input.state.currentMouse.x << ',' << surface.input.state.currentMouse.y
              << " action=" << surface.input.state.actionState << " dirty=" << watcher.getHaveEdited() << '\n';
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_MIDDLE_ZOOM_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File folder(output);
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(folder.getChildFile(name + ".bin").replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
}

}

TEST_CASE("Original Time and Guide middle zoom retains selected pixels and survives held exit until release",
          "[cycle][original-middle-zoom][time][guide]") {
    for (const bool guide : { false, true }) {
        Fixture fixture;
        auto surface = guide ? fixture.guideSurface() : fixture.time();
        const juce::ScopedValueSetter<juce::ModifierKeys> keys(juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
        if (guide) {
            for (const int index : { 4, 5 }) {
                const auto* vertex = surface.input.getMesh()->getVerts()[index];
                click(surface, surface.pixel(vertex->values[Vertex::Phase], vertex->values[Vertex::Amp]),
                        index == 4 ? 0 : juce::ModifierKeys::shiftModifier);
            }
        } else {
            for (const int x : { 0, 206, 319 }) {
                click(surface, { x, 252 }, x == 0 ? 0 : juce::ModifierKeys::shiftModifier);
            }
        }
        surface.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        auto& watcher = fixture.repo.get<EditWatcher>("EditWatcher");
        watcher.reset();
        REQUIRE(surface.input.selectionCorners.size() == 4);
        const auto selection = surface.input.getSelected();
        const auto corners = surface.input.selectionCorners;
        const auto box = surface.input.finalSelection;
        const auto before = values(surface);
        const auto quiet = fixture.counts();
        const auto initial = surface.panel.getZoomPanel()->rect;
        const auto scrollbar = horizontalRange(surface.panel);
        const juce::Point<int> start(300, 200);
        const auto prefix = juce::String(guide ? "guide" : "time");
        surface.input.mouseDown(pointer(surface, start, start, juce::ModifierKeys::middleButtonModifier));
        REQUIRE(surface.input.state.actionState == PanelState::MiddleZooming);
        REQUIRE(horizontalRange(surface.panel) == scrollbar);
        evidence(fixture, surface, prefix + "-down");
        for (int move = 1; move <= 2; ++move) {
            const auto position = start.translated(20 * move, -80 * move);
            surface.input.mouseDrag(pointer(surface, position, start, juce::ModifierKeys::middleButtonModifier));
            surface.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
            REQUIRE(surface.panel.getZoomPanel()->rect.w < initial.w);
            REQUIRE(surface.panel.getZoomPanel()->rect.y == initial.y);
            REQUIRE(surface.panel.getZoomPanel()->rect.h == initial.h);
            REQUIRE(surface.input.finalSelection == box);
            REQUIRE(surface.input.selectionCorners == corners);
            REQUIRE(horizontalRange(surface.panel) == scrollbar);
            evidence(fixture, surface, prefix + "-move" + juce::String(move));
            if (move == 1) {
                const auto zoom = surface.panel.getZoomPanel()->rect;
                surface.input.mouseExit(pointer(surface, { -1, -1 }, start, juce::ModifierKeys::middleButtonModifier));
                REQUIRE(surface.input.state.actionState == PanelState::MiddleZooming);
                REQUIRE(surface.panel.getZoomPanel()->rect == zoom);
                REQUIRE(horizontalRange(surface.panel) == scrollbar);
                evidence(fixture, surface, prefix + "-held-exit");
            }
        }
        surface.input.mouseUp(pointer(surface, start.translated(40, -160), start));
        surface.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(surface.input.finalSelection == box);
        REQUIRE(surface.input.selectionCorners == corners);
        evidence(fixture, surface, prefix + "-release");
        REQUIRE(horizontalRange(surface.panel) == scrollbar);
        const auto beforeWheel = surface.panel.getZoomPanel()->rect;
        juce::MouseWheelDetails wheel {};
        wheel.deltaY = 1.f;
        surface.input.mouseWheelMove(pointer(surface, start, start), wheel);
        REQUIRE(surface.panel.getZoomPanel()->rect.w < beforeWheel.w);
        const auto wheelZoom = surface.panel.getZoomPanel()->rect;
        const std::array<double, 2> notifiedRange { double(wheelZoom.x), double(wheelZoom.w) };
        REQUIRE(horizontalRange(surface.panel) == notifiedRange);
        if (guide) {
            REQUIRE(surface.input.selectionCorners != corners);
        } else {
            REQUIRE(surface.input.finalSelection == box);
            REQUIRE(surface.input.selectionCorners == corners);
        }
        evidence(fixture, surface, prefix + "-wheel");
        const auto wheelCorners = surface.input.selectionCorners;
        wheel.deltaY = 1.f;
        surface.input.mouseWheelMove(pointer(surface, start, start, 0, juce::ModifierKeys::shiftModifier), wheel);
        REQUIRE(surface.panel.getZoomPanel()->rect.x != wheelZoom.x);
        REQUIRE(surface.input.selectionCorners == wheelCorners);
        REQUIRE(horizontalRange(surface.panel) == notifiedRange);
        REQUIRE(surface.input.getSelected() == selection);
        REQUIRE(values(surface) == before);
        REQUIRE(fixture.counts() == quiet);
        REQUIRE_FALSE(watcher.getHaveEdited());
        REQUIRE_FALSE(watcher.getUndoManager().canUndo());
    }
}
