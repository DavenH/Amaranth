#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/Effects/Delay.h>
#include <Audio/Effects/Equalizer.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/GuideCurveProvider.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>
#include <Inter/UndoableActions.h>
#include <UI/IConsole.h>
#include <UI/Panels/GLPanelRenderer.h>
#include <UI/Panels/Texture.h>
#include <UI/Widgets/Knob.h>
#include <Util/LogRegions.h>

#include "CycleTestHarness.h"
#include "OriginalTimeDepthLines.h"
#include "../../CycleMeshLibraryConfig.h"
#include "../../CycleTour.h"
#include "../../GraphicProductsSource.h"
#include "../../SpectrumGraphicSource.h"
#include "../../../Inter/SpectrumInter2D.h"
#include "../../../UI/Effects/DelayUI.h"
#include "../../../UI/Panels/VertexPropertiesPanel.h"
#include "../../../UI/Panels/Morphing/MorphPanel.h"
#include "../../../UI/Panels/PlaybackPanel.h"
#include "../../../UI/VertexPanels/Spectrum2D.h"
#include "../../../UI/VertexPanels/Spectrum3D.h"
#include "../../../UI/VertexPanels/Waveform3D.h"
#include "../../../UI/VisualDsp.h"
#include "../../../Updating/VisualDspUpdater.h"
#include "../../../Util/CycleEnums.h"

// Shared original Spectrum fixture, literal renderer recorder and factual writers.
// Keep existing capture field order unchanged; each caller chooses its output directory.
namespace OriginalSpectrumTrace {
namespace {

namespace Presentation = Spectrum2DPresentation;

template<class Tag, typename Tag::Type Member>
struct PrivateRead {
    friend typename Tag::Type member(Tag) { return Member; }
};

struct GrabTexture {
    using Type = Texture* Panel::*;
    friend Type member(GrabTexture);
};

struct Refresh {
    using Type = void (Spectrum2D::*)();
    friend Type member(Refresh);
};

struct Prepared {
    using Type = Presentation::Prepared Spectrum2D::*;
    friend Type member(Prepared);
};

struct Frame {
    using Type = Presentation::Frame Spectrum2D::*;
    friend Type member(Frame);
};

struct State {
    using Type = Presentation::State Spectrum2D::*;
    friend Type member(State);
};

struct CyclicLines {
    using Type = bool Panel2D::*;
    friend Type member(CyclicLines);
};

struct AlwaysDepth {
    using Type = bool Panel::*;
    friend Type member(AlwaysDepth);
};

struct GuideApplicable {
    using Type = bool Panel::*;
    friend Type member(GuideApplicable);
};

struct LinesAfterFill {
    using Type = bool Panel::*;
    friend Type member(LinesAfterFill);
};

template struct PrivateRead<GrabTexture, &Panel::grabTex>;
template struct PrivateRead<Refresh, &Spectrum2D::refreshPresentation>;
template struct PrivateRead<Prepared, &Spectrum2D::prepared>;
template struct PrivateRead<Frame, &Spectrum2D::presentationFrame>;
template struct PrivateRead<State, &Spectrum2D::presentationState>;
template struct PrivateRead<CyclicLines, &Panel2D::cyclicLines>;
template struct PrivateRead<AlwaysDepth, &Panel::alwaysDrawDepthLines>;
template struct PrivateRead<GuideApplicable, &Panel::guideCurveApplicable>;
template struct PrivateRead<LinesAfterFill, &Panel::drawLinesAfterFill>;

// Literal submissions from the actual Panel/Panel2D paint methods. The command
// vocabulary is shared with the existing original Time depth evidence.
class AuthoredRecorder final : public GLPanelRenderer {
public:
    using Kind = OriginalTimeDepthLines::Kind;
    using Command = OriginalTimeDepthLines::Command;

    AuthoredRecorder() : GLPanelRenderer(nullptr) {}

    void setCurrentColour(const Color& value) override { ink = value; }
    void setCurrentColour(float r, float g, float b) override { ink = Color(r, g, b); }
    void setCurrentColour(float r, float g, float b, float a) override { ink = Color(r, g, b, a); }
    void setCurrentLineWidth(float value) override { width = value; }
    void enableSmoothing() override {}
    void disableSmoothing() override {}

    void drawLine(float x1, float y1, float x2, float y2, bool scale) override {
        commands.push_back({ Kind::Line, scale, width, ink, ink, { { x1, y1 }, { x2, y2 } } });
    }

    void drawLine(float x1, float y1, float x2, float y2, const Color& first, const Color& last) override {
        commands.push_back({ Kind::Gradient, false, width, first, last, { { x1, y1 }, { x2, y2 } } });
    }

    void drawPoint(float size, Vertex2 point, bool scale) override {
        commands.push_back({ Kind::Point, scale, size, ink, ink, { point } });
    }

    void drawLineStrip(BufferXY& positions, bool scale) override { append(Kind::Strip, width, positions, scale); }
    void drawPoints(float size, BufferXY& positions, bool scale) override { append(Kind::Point, size, positions, scale); }

    std::vector<Command> commands;

private:
    void append(Kind kind, float size, BufferXY& positions, bool scale) {
        Command command { kind, scale, size, ink, ink, {} };
        command.positions.reserve(static_cast<std::size_t>(positions.size()));
        for (int index = 0; index < positions.size(); ++index) {
            command.positions.emplace_back(positions.x[index], positions.y[index]);
        }
        commands.push_back(std::move(command));
    }

    Color ink;
    float width {};
};

class CoordinateConsole final : public IConsole {
public:
    explicit CoordinateConsole(SingletonRepo& repo) : IConsole(&repo, "SpectrumHoverObserver") {}

    void write(const juce::String& text, int value) override {
        message = text;
        priority = value;
        ++writes;
    }
    void setKeys(const juce::String& value) override { keys = value; }
    void setMouseUsage(const MouseUsage& value) override { usage = value; }
    void reset() override { message.clear(); }

    juce::String message;
    juce::String keys;
    MouseUsage usage;
    int priority {};
    std::size_t writes {};
};

struct Updates final : Updateable::Listener {
    void preUpdateHook(int type) override {
        events += type == Update || type == ReduceDetail || type == RestoreDetail;
        updates += type == Update;
        reductions += type == ReduceDetail;
        restores += type == RestoreDetail;
    }
    std::uint64_t events {};
    std::uint64_t updates {};
    std::uint64_t reductions {};
    std::uint64_t restores {};
};

juce::MouseEvent pointer(juce::Component& component, juce::Point<int> position) {
    return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(), juce::ModifierKeys(),
             1.f, 0.f, 0.f, 0.f, 0.f, &component, &component, juce::Time(1), position.toFloat(),
             juce::Time(1), 1, false };
}

struct Fixture {
    Fixture() :
            repo       (harness.getRepo())
        ,   panel      (repo.get<Spectrum2D>("Spectrum2D"))
        ,   interactor (repo.get<SpectrumInter2D>("SpectrumInter2D"))
        ,   surface    (repo.get<Spectrum3D>("Spectrum3D"))
        ,   products   (repo)
        ,   console    (repo)
        ,   previous   (repo.getConsolePtr()) {
        CycleMeshLibraryConfig::configure(repo.get<MeshLibrary>("MeshLibrary"));
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
            REQUIRE(repo.get<Document>("Document").open(
                    juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
            auto& settings = repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::Tool) = Tools::Selector;
            settings.getGlobalSetting(AppSettings::DrawWave) = 0;
            settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
            settings.getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) = 0;
            canvas = panel.getComponent();
            REQUIRE(canvas != nullptr);
            canvas->setSize(600, 260);
            repo.get<Waveform3D>("Waveform3D").Panel::getComponent()->setSize(64, 260);
            surface.Panel::getComponent()->setSize(64, 260);
            repo.get<SynthAudioSource>("SynthAudioSource").getEqualizer().parameters().setEnabled(false);
        }
        repo.get<Updater>("Updater").setThrottling(false, 0);
        auto& updates = repo.get<VisualDspUpdater>("VisualDspUpdater");
        const std::array<Updateable*, 7> observed {
            &repo.get<TimeRasterizer>("TimeRasterizer"),
            &repo.get<SpectRasterizer>("SpectRasterizer"),
            &repo.get<PhaseRasterizer>("PhaseRasterizer"), updates.getTimeProcessor(),
            updates.getEnvProcessor(), updates.getFFTProcessor(), updates.getFXProcessor()
        };
        for (std::size_t index = 0; index < observed.size(); ++index) {
            observed[index]->addListener(&work[index]);
        }
        repo.setConsole(&console);
    }

    ~Fixture() { repo.setConsole(previous); }

    void mode(bool magnitude) {
        CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
        surface.modeChanged(magnitude, false);
        REQUIRE(products.prepare(repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels()).status
                == GraphicProductsSource::Status::Ready);
        const auto raw = SpectrumGraphicSource(repo).prepareCrossSection();
        REQUIRE((raw.status == SpectrumGraphicSource::Status::Ready || raw.status == SpectrumGraphicSource::Status::Empty));
        interactor.clearSelectedAndCurrent();
        interactor.performUpdate(Update);
        repo.get<EditWatcher>("EditWatcher").reset();
    }

    std::array<std::uint64_t, 13> counts() const {
        std::array<std::uint64_t, 13> result {};
        for (std::size_t index = 0; index < work.size(); ++index) {
            result[index] = work[index].events;
        }
        auto& guides = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        const auto copies = MeshOperationDiagnostics::counts();
        result[7] = guides.preparationCount();
        result[8] = guides.waveformPreparationCount();
        result[9] = copies.deepMeshCopies;
        result[10] = copies.ownerEntriesCopied;
        result[11] = copies.jsonWrites;
        result[12] = copies.xmlWrites;
        return result;
    }

    void refreshPresentation() { (panel.*member(Refresh {}))(); }
    const Presentation::Prepared& prepared() const { return panel.*member(Prepared {}); }
    const Presentation::State& state() const { return panel.*member(State {}); }
    const Presentation::Frame& frame() const { return panel.*member(Frame {}); }

    // Original listener registrations have no removal operation.
    std::array<Updates, 7> work;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    Spectrum2D& panel;
    SpectrumInter2D& interactor;
    Spectrum3D& surface;
    GraphicProductsSource products;
    CoordinateConsole console;
    IConsole* previous {};
    juce::Component* canvas {};
};

void colour(juce::MemoryOutputStream& bytes, const Color& value) {
    for (const float channel : value.v) {
        bytes.writeFloat(channel);
    }
}

void evidence(Fixture& fixture, const juce::String& name) {
    const auto& prepared = fixture.prepared();
    const auto& frame = fixture.frame();
    auto& visual = fixture.repo.get<VisualDsp>("VisualDsp");
    const juce::ScopedLock lock(visual.getCalculationLock());
    const auto& columns = visual.getFreqColumns();
    REQUIRE_FALSE(columns.empty());
    const float progress = fixture.repo.get<PlaybackPanel>("PlaybackPanel").getProgress();
    const int selected = int((columns.size() - 1) * progress);
    REQUIRE(juce::isPositiveAndBelow(selected, int(columns.size())));
    const auto& column = columns[static_cast<std::size_t>(selected)];
    const auto ramp = fixture.repo.get<LogRegions>("LogRegions").getRegion(column.midiKey);
    const int harmonic = fixture.interactor.getClosestHarmonic();
    REQUIRE(juce::isPositiveAndBelow(harmonic, column.size()));
    REQUIRE(juce::isPositiveAndBelow(harmonic, ramp.size()));
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    for (const int value : { int(prepared.magnitude), int(fixture.state().mouseOver), harmonic, selected,
            int(column.midiKey), prepared.currentMidiKey, prepared.phaseScale, fixture.console.priority }) {
        bytes.writeInt(value);
    }
    const auto bounds = fixture.panel.getViewportBounds();
    const auto zoom = fixture.panel.getZoomPanel()->rect;
    for (const float value : { progress, fixture.interactor.state.currentMouse.x,
            fixture.interactor.state.currentMouse.y, float(bounds.width), float(bounds.height),
            float(bounds.paddingLeft), float(bounds.paddingRight), float(bounds.verticalPadding),
            zoom.x, zoom.y, zoom.w, zoom.h, column[harmonic], ramp[harmonic] }) {
        bytes.writeFloat(value);
    }
    bytes.writeString(fixture.console.message);
    bytes.writeString(fixture.console.keys);
    for (const bool value : { fixture.console.usage.left, fixture.console.usage.right,
                             fixture.console.usage.scroll, fixture.console.usage.middle }) {
        bytes.writeBool(value);
    }
    for (auto values : { Buffer<const float>(column.get(), column.size()),
                              Buffer<const float>(ramp.get(), ramp.size()) }) {
        bytes.writeInt(values.size());
        for (const float value : values) {
            bytes.writeFloat(value);
        }
    }
    const int highlights = fixture.state().mouseOver ? 3 : 0;
    bytes.writeInt(highlights);
    REQUIRE(frame.beforeTail.size() >= static_cast<std::size_t>(highlights));
    for (int index = 0; index < highlights; ++index) {
        std::visit([&](const auto& command) {
            using Command = std::decay_t<decltype(command)>;
            if constexpr (std::is_same_v<Command, Presentation::Fill> || std::is_same_v<Command, Presentation::Line>) {
                bytes.writeInt(std::is_same_v<Command, Presentation::Fill> ? 1 : 2);
                for (const float value : { command.x1, command.y1, command.x2, command.y2 }) {
                    bytes.writeFloat(value);
                }
                colour(bytes, command.first);
                colour(bytes, command.second);
            } else {
                FAIL("The original hover submission must be one fill followed by two lines");
            }
        }, frame.beforeTail[static_cast<std::size_t>(index)]);
    }
    for (const auto count : { frame.background.size(), frame.beforeTail.size(), frame.denseTail.positions.size(),
                             frame.afterTail.size(), frame.labels.size() }) {
        bytes.writeInt(int(count));
    }
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_SPECTRUM_HOVER_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name + ".bin").loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes.getDataSize());
        REQUIRE(std::memcmp(expected.getData(), bytes.getData(), expected.getSize()) == 0);
    }
    std::cout << "SpectrumHover " << name << " harmonic=" << harmonic << " column=" << selected
              << " key=" << column.midiKey << " hovered=" << fixture.state().mouseOver
              << " message=" << fixture.console.message << '\n';
    const auto directory = juce::SystemStats::getEnvironmentVariable("CYCLE_SPECTRUM_HOVER_EVIDENCE_DIR", {});
    if (directory.isNotEmpty()) {
        const juce::File folder(directory);
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(folder.getChildFile(name + ".bin").replaceWithData(bytes.getData(), bytes.getDataSize()));
        juce::DynamicObject::Ptr report = new juce::DynamicObject();
        report->setProperty("harmonic", harmonic);
        report->setProperty("column", selected);
        report->setProperty("midiKey", column.midiKey);
        report->setProperty("mouseOver", fixture.state().mouseOver);
        report->setProperty("message", fixture.console.message);
        report->setProperty("keys", fixture.console.keys);
        report->setProperty("highlightCommands", highlights);
        REQUIRE(folder.getChildFile(name + ".json").replaceWithText(juce::JSON::toString(juce::var(report.get()))));
    }
}

void authoredEvidence(Fixture& fixture, const juce::String& name, const AuthoredRecorder& recorder,
                      const std::array<int, 5>& passEnds,
                      const char* originalEnvironment = "CYCLE_SPECTRUM_AUTHORED_ORIGINAL_DIR",
                      const char* evidenceEnvironment = "CYCLE_SPECTRUM_AUTHORED_EVIDENCE_DIR") {
    const auto snapshot = fixture.interactor.rasterizerSnapshot();
    auto* mesh = fixture.interactor.getMesh();
    REQUIRE(mesh != nullptr);
    const auto& vertices = mesh->getVerts();
    const auto& cubes = mesh->getCubes();
    std::unordered_map<Vertex*, int> vertexIndices;
    std::unordered_map<VertCube*, int> cubeIndices;
    for (std::size_t index = 0; index < vertices.size(); ++index) {
        vertexIndices.emplace(vertices[index], int(index));
    }
    for (std::size_t index = 0; index < cubes.size(); ++index) {
        cubeIndices.emplace(cubes[index], int(index));
    }
    const auto identity = [](const auto& indices, auto* pointer) {
        if (pointer == nullptr) {
            return -1;
        }
        const auto found = indices.find(pointer);
        REQUIRE(found != indices.end());
        return found->second;
    };
    auto& settings = fixture.repo.get<Settings>("Settings");
    const auto source = SpectrumGraphicSource(fixture.repo).preparedCurrent();
    const auto bounds = fixture.panel.getViewportBounds();
    const auto zoom = fixture.panel.getZoomPanel()->rect;
    const auto morph = fixture.interactor.getMorphPosition();
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    for (const int value : { source.group, source.layer, source.mode, int(source.active),
            int(source.bipolar), fixture.interactor.dims.x, fixture.interactor.dims.y,
            fixture.interactor.dims.numHidden(), int(fixture.panel.*member(CyclicLines {})),
            int(fixture.panel.*member(AlwaysDepth {})), int(fixture.panel.*member(GuideApplicable {})),
            int(fixture.panel.isSpeedApplicable()), int(fixture.panel.*member(LinesAfterFill {})),
            int(fixture.panel.isScratchApplicable()), fixture.panel.getLayerScratchChannel(),
            settings.getGlobalSettingValue(AppSettings::ViewStage),
            settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover), int(fixture.panel.isMouseOver()),
            settings.getGlobalSettingValue(AppSettings::PointSizeScale), int(snapshot.isSampleable()),
            snapshot.zeroIndex(), snapshot.oneIndex(), snapshot.paddingSize(), int(snapshot.wrapsVertices()) }) {
        bytes.writeInt(value);
    }
    bytes.writeInt(fixture.repo.get<SpectRasterizer>("SpectRasterizer").getNoiseSeed());
    bytes.writeInt(fixture.repo.get<PhaseRasterizer>("PhaseRasterizer").getNoiseSeed());
    for (int dimension = Vertex::Time; dimension <= Vertex::Blue; ++dimension) {
        bytes.writeInt(int(fixture.panel.shouldDrawDepthLine(dimension)));
        bytes.writeInt(int(fixture.panel.shouldDrawDepthPoint(dimension)));
    }
    for (const float value : { float(bounds.width), float(bounds.height), float(bounds.paddingLeft),
            float(bounds.paddingRight), float(bounds.verticalPadding), zoom.x, zoom.y, zoom.w, zoom.h,
            source.frequencyMinimum, source.frequencyMaximum }) {
        bytes.writeFloat(value);
    }
    for (int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        bytes.writeFloat(morph[dimension].getCurrentValue());
        bytes.writeFloat(morph[dimension].getTargetValue());
        bytes.writeFloat(morph.depthAt(dimension));
    }
    bytes.writeInt(int(vertices.size()));
    for (auto* vertex : vertices) {
        for (const float value : vertex->values) {
            bytes.writeFloat(value);
        }
        bytes.writeInt(vertex->owners.size());
        for (auto* owner : vertex->owners) {
            bytes.writeInt(identity(cubeIndices, owner));
        }
    }
    bytes.writeInt(int(cubes.size()));
    for (auto* cube : cubes) {
        for (int corner = 0; corner < VertCube::numVerts; ++corner) {
            bytes.writeInt(identity(vertexIndices, cube->getVertex(corner)));
        }
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            bytes.writeInt(cube->guideCurveAt(dimension));
            bytes.writeFloat(cube->guideCurveGainAt(dimension));
        }
    }
    bytes.writeInt(int(snapshot.intercepts().size()));
    for (const auto& intercept : snapshot.intercepts()) {
        bytes.writeInt(identity(cubeIndices, intercept.cube));
        for (const float value : { intercept.x, intercept.y, intercept.shp, intercept.adjustedX }) {
            bytes.writeFloat(value);
        }
        for (const bool value : { intercept.padBefore, intercept.padAfter, intercept.isWrapped }) {
            bytes.writeInt(int(value));
        }
    }
    bytes.writeInt(int(snapshot.colorPoints().size()));
    for (const auto& point : snapshot.colorPoints()) {
        bytes.writeInt(identity(cubeIndices, point.cube));
        bytes.writeInt(point.num);
        for (const auto position : { point.before, point.mid, point.after }) {
            bytes.writeFloat(position.x);
            bytes.writeFloat(position.y);
        }
    }
    bytes.writeInt(int(fixture.interactor.depthVerts.size()));
    for (const auto& point : fixture.interactor.depthVerts) {
        bytes.writeInt(identity(vertexIndices, point.vert));
        for (const float value : { point.x, point.y, point.alpha }) {
            bytes.writeFloat(value);
        }
    }
    for (const int value : { identity(vertexIndices, fixture.interactor.state.currentVertex),
            identity(cubeIndices, fixture.interactor.state.currentCube), fixture.interactor.state.currentIcpt,
            fixture.interactor.state.currentFreeVert }) {
        bytes.writeInt(value);
    }
    bytes.writeInt(int(fixture.interactor.getSelected().size()));
    for (auto* vertex : fixture.interactor.getSelected()) {
        bytes.writeInt(identity(vertexIndices, vertex));
    }
    bytes.writeInt(int(fixture.interactor.getSelectedMovingVerts().size()));
    for (const auto& frame : fixture.interactor.getSelectedMovingVerts()) {
        bytes.writeInt(identity(vertexIndices, frame.vert));
        for (const float value : { frame.origin.x, frame.origin.y, frame.lastValid.x, frame.lastValid.y }) {
            bytes.writeFloat(value);
        }
    }
    for (auto values : { snapshot.waveX(), snapshot.waveY() }) {
        bytes.writeInt(values.size());
        for (const float value : values) {
            bytes.writeFloat(value);
        }
    }
    for (const int end : passEnds) {
        bytes.writeInt(end);
    }
    bytes.writeInt(int(recorder.commands.size()));
    for (const auto& command : recorder.commands) {
        bytes.writeInt(int(command.kind));
        bytes.writeInt(int(command.scale));
        bytes.writeFloat(command.width);
        colour(bytes, command.first);
        colour(bytes, command.last);
        bytes.writeInt(int(command.positions.size()));
        for (const auto position : command.positions) {
            bytes.writeFloat(position.x);
            bytes.writeFloat(position.y);
        }
    }
    const auto original = juce::SystemStats::getEnvironmentVariable(originalEnvironment, {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name + ".bin").loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes.getDataSize());
        REQUIRE(std::memcmp(expected.getData(), bytes.getData(), expected.getSize()) == 0);
    }
    std::cout << "SpectrumAuthored " << name << " vertices=" << vertices.size() << " cubes=" << cubes.size()
              << " intercepts=" << snapshot.intercepts().size() << " colorPoints=" << snapshot.colorPoints().size()
              << " free=" << fixture.interactor.depthVerts.size() << " selected=" << fixture.interactor.getSelected().size()
              << " commands=" << recorder.commands.size() << " bytes=" << bytes.getDataSize() << '\n';
    const auto directory = juce::SystemStats::getEnvironmentVariable(evidenceEnvironment, {});
    if (directory.isNotEmpty()) {
        const juce::File folder(directory);
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(folder.getChildFile(name + ".bin").replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
}

struct SelectionTexture {
    explicit SelectionTexture(Panel& panel) :
            panel    (panel)
        ,   previous (panel.*member(GrabTexture {})) {
        texture.rect.setSize(24.f, 24.f);
        if (previous == nullptr) {
            panel.*member(GrabTexture {}) = &texture;
        }
    }
    ~SelectionTexture() { panel.*member(GrabTexture {}) = previous; }

    Panel& panel;
    Texture* previous {};
    Texture texture;
};

int storageIndex(const Mesh& mesh, const Vertex* vertex) {
    if (vertex == nullptr) {
        return -1;
    }
    const auto& vertices = mesh.getVerts();
    const auto found = std::find(vertices.begin(), vertices.end(), vertex);
    REQUIRE(found != vertices.end());
    return int(found - vertices.begin());
}

struct SelectionFrame {
    int vertex {};
    std::array<float, 4> position {};
    std::array<float, Vertex::numElements> values {};
};

struct SelectionCallback {
    int kind {};
    bool inspectorFocused {};
    std::vector<int> selected;
    std::vector<SelectionFrame> frames;
};

class SelectionObserver final : public InteractorListener {
public:
    explicit SelectionObserver(Fixture& fixture) :
            previousRaw (fixture.interactor.rasterizerSnapshot())
        ,   fixture     (fixture) {
        fixture.interactor.addListener(this);
    }
    ~SelectionObserver() override { fixture.interactor.removeListener(this); }

    void selectionChanged(Mesh*, const std::vector<VertexFrame>& frames) override { capture(1, frames); }
    void focusGained(Interactor*) override { capture(2, fixture.interactor.getSelectedMovingVerts()); }

    std::vector<SelectionCallback> callbacks;
    Rasterization::SnapshotView previousRaw;

private:
    void capture(int kind, const std::vector<VertexFrame>& frames) {
        auto& mesh = *fixture.interactor.getMesh();
        SelectionCallback event;
        event.kind = kind;
        event.inspectorFocused = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel")
                .getCurrentInteractor() == &fixture.interactor;
        for (auto* vertex : fixture.interactor.getSelected()) {
            event.selected.push_back(storageIndex(mesh, vertex));
        }
        for (const auto& frame : frames) {
            SelectionFrame fact;
            fact.vertex = storageIndex(mesh, frame.vert);
            fact.position = { frame.origin.x, frame.origin.y, frame.lastValid.x, frame.lastValid.y };
            std::copy_n(frame.vert->values, Vertex::numElements, fact.values.begin());
            event.frames.push_back(fact);
        }
        callbacks.push_back(std::move(event));
    }

    Fixture& fixture;
};

juce::MouseEvent selectionPointer(Fixture& fixture, juce::Point<int> pixel, int flags) {
    const juce::ModifierKeys modifiers(flags);
    juce::ModifierKeys::currentModifiers = modifiers;
    return { juce::Desktop::getInstance().getMainMouseSource(), pixel.toFloat(), modifiers,
             1.f, 0.f, 0.f, 0.f, 0.f, fixture.canvas, fixture.canvas, juce::Time(1), pixel.toFloat(),
             juce::Time(1), 1, false };
}

juce::Point<int> selectionPixel(Fixture& fixture, float phase, float amplitude) {
    return { juce::roundToInt(fixture.panel.sx(phase)), juce::roundToInt(fixture.panel.sy(amplitude)) };
}

void settleSelection(Fixture& fixture) {
    fixture.interactor.AsyncUIUpdater::handleUpdateNowIfNeeded();
    fixture.interactor.getOppositeInteractor()->AsyncUIUpdater::handleUpdateNowIfNeeded();
}

void recordSelectionPaint(Fixture& fixture, AuthoredRecorder& recorder, std::array<int, 5>& ends) {
    auto* previous = fixture.panel.getPanelRenderer();
    struct RestoreRenderer {
        Panel& panel;
        PanelRenderer* previous;
        ~RestoreRenderer() { panel.setPanelRenderer(previous); }
    } restore { fixture.panel, previous };
    fixture.panel.setPanelRenderer(&recorder);
    const juce::ScopedLock audio(fixture.repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const juce::ScopedLock calculation(fixture.repo.get<VisualDsp>("VisualDsp").getCalculationLock());
    const GuideCurveProvider::ScopedAccess access(fixture.repo.getGuideCurveProviderPtr());
    fixture.panel.updateVertexSizes();
    fixture.panel.drawInterceptLines();
    ends[0] = int(recorder.commands.size());
    fixture.panel.drawDepthLinesAndVerts();
    ends[1] = int(recorder.commands.size());
    fixture.panel.drawInterceptsAndHighlightClosest();
    ends[2] = int(recorder.commands.size());
    fixture.panel.drawViewableVerts();
    ends[3] = int(recorder.commands.size());
    fixture.panel.highlightSelectedVerts();
    ends[4] = int(recorder.commands.size());
}

void selectionEvidence(Fixture& fixture, SelectionObserver& observer, const Updates& opposite,
                       const std::array<std::uint64_t, 13>& baseline, const juce::String& name,
                       int event, juce::Point<int> pixel = {}, int flags = 0,
                       int dimension = -1, double requested = 0,
                       const char* originalEnvironment = "CYCLE_SPECTRUM_SELECTION_ORIGINAL_DIR",
                       const char* evidenceEnvironment = "CYCLE_SPECTRUM_SELECTION_EVIDENCE_DIR") {
    AuthoredRecorder recorder;
    std::array<int, 5> ends {};
    recordSelectionPaint(fixture, recorder, ends);
    authoredEvidence(fixture, name, recorder, ends, originalEnvironment, evidenceEnvironment);
    const auto counts = fixture.counts();
    auto& input = fixture.interactor;
    auto& inspector = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
    auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
    auto& settings = fixture.repo.get<Settings>("Settings");
    auto* other = input.getOppositeInteractor();
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    for (const int value : { event, pixel.x, pixel.y, flags, dimension, int(input.state.actionState),
            input.state.values[PanelState::HighlitCorner], int(input.state.mouseFlags[PanelState::WithinReshapeThresh]),
            input.getClosestHarmonic(), int(inspector.getCurrentInteractor() == &input),
            int(input.getMesh()->getCubes().size() < 6), -1, -1,
            settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime),
            settings.getGlobalSettingValue(AppSettings::SelectWithRight),
            settings.getGlobalSettingValue(AppSettings::LinkYellow),
            settings.getGlobalSettingValue(AppSettings::LinkRed),
            settings.getGlobalSettingValue(AppSettings::LinkBlue),
            settings.getGlobalSettingValue(AppSettings::Tool),
            juce::ModifierKeys::currentModifiers.getRawFlags() }) {
        bytes.writeInt(value);
    }
    const auto currentRaw = input.rasterizerSnapshot();
    bytes.writeInt(int(&currentRaw.intercepts() != &observer.previousRaw.intercepts()));
    observer.previousRaw = currentRaw;
    for (const char* role : { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" }) {
        bytes.writeInt(int(fixture.repo.get<GraphicRasterizer>(role).isDetailReduced()));
    }
    bytes.writeDouble(requested);
    for (const float value : { input.state.currentMouse.x, input.state.currentMouse.y,
            input.state.start.x, input.state.start.y, float(input.finalSelection.getX()), float(input.finalSelection.getY()),
            float(input.finalSelection.getWidth()), float(input.finalSelection.getHeight()) }) {
        bytes.writeFloat(value);
    }
    for (std::size_t index = 0; index < counts.size(); ++index) {
        bytes.writeInt64(juce::int64(counts[index] - baseline[index]));
    }
    for (const auto& work : fixture.work) {
        bytes.writeInt64(juce::int64(work.updates));
        bytes.writeInt64(juce::int64(work.reductions));
        bytes.writeInt64(juce::int64(work.restores));
    }
    bytes.writeInt64(juce::int64(opposite.events));
    bytes.writeInt(int(other->depthVerts.size()));
    for (const auto& point : other->depthVerts) {
        bytes.writeInt(storageIndex(*other->getMesh(), point.vert));
        bytes.writeFloat(point.x);
        bytes.writeFloat(point.y);
        bytes.writeFloat(point.alpha);
    }
    bytes.writeInt(int(observer.callbacks.size()));
    for (const auto& callback : observer.callbacks) {
        bytes.writeInt(callback.kind);
        bytes.writeInt(int(callback.inspectorFocused));
        bytes.writeInt(int(callback.selected.size()));
        for (const int index : callback.selected) {
            bytes.writeInt(index);
        }
        bytes.writeInt(int(callback.frames.size()));
        for (const auto& frame : callback.frames) {
            bytes.writeInt(frame.vertex);
            for (const float value : frame.position) {
                bytes.writeFloat(value);
            }
            for (const float value : frame.values) {
                bytes.writeFloat(value);
            }
        }
    }
    const std::array<int, Vertex::numElements> targets { CycleTour::TargTimeSlider, CycleTour::TargPhsSlider,
            CycleTour::TargAmpSlider, CycleTour::TargKeySlider, CycleTour::TargMorphSlider, CycleTour::TargCrvSlider };
    for (int index = 0; index < Vertex::numElements; ++index) {
        bytes.writeString(input.vertexProps.dimensionNames[index]);
        bytes.writeInt(int(input.vertexProps.sliderApplicable[index]));
        bytes.writeInt(int(input.vertexProps.guideCurveApplicable[index]));
        bytes.writeFloat(input.vertexLimits[index].getStart());
        bytes.writeFloat(input.vertexLimits[index].getEnd());
        const int target = targets[static_cast<std::size_t>(index)];
        auto* slider = dynamic_cast<juce::Slider*>(inspector.getComponent(target));
        REQUIRE(slider != nullptr);
        bytes.writeDouble(slider->getValue());
        bytes.writeInt(int(slider->isEnabled()));
        bytes.writeDouble(slider->getMinimum());
        bytes.writeDouble(slider->getMaximum());
    }
    bytes.writeInt(int(input.vertexProps.isEnvelope));
    bytes.writeInt(int(input.vertexProps.ampVsPhaseApplicable));
    juce::Array<const juce::UndoableAction*> actions;
    watch.getUndoManager().getActionsInCurrentTransaction(actions);
    for (const int value : { int(watch.getHaveEdited()), int(watch.getUndoManager().canUndo()),
                            int(watch.getUndoManager().canRedo()), actions.size() }) {
        bytes.writeInt(value);
    }
    const auto original = juce::SystemStats::getEnvironmentVariable(originalEnvironment, {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name + ".selection.bin").loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes.getDataSize());
        REQUIRE(std::memcmp(expected.getData(), bytes.getData(), expected.getSize()) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable(evidenceEnvironment, {});
    if (output.isNotEmpty()) {
        const auto file = juce::File(output).getChildFile(name + ".selection.bin");
        REQUIRE(file.getParentDirectory().createDirectory().wasOk());
        REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
    std::cout << "SpectrumSelection " << name << " event=" << event << " action=" << int(input.state.actionState)
              << " selected=" << input.getSelected().size() << " frames=" << input.getSelectedMovingVerts().size()
              << " callbacks=" << observer.callbacks.size() << " oppositeWrapperHooks=" << opposite.events
              << " releaseEnablementEligible=" << (input.getMesh()->getCubes().size() < 6)
              << " directOppositeCalls=unexposed directEnablementCalls=unexposed work=";
    for (std::size_t index = 0; index < counts.size(); ++index) {
        std::cout << (index == 0 ? "" : ",") << counts[index] - baseline[index];
    }
    std::cout << '\n';
}

std::vector<std::array<float, Vertex::numElements>> selectionValues(Fixture& fixture) {
    std::vector<std::array<float, Vertex::numElements>> result;
    for (const auto* vertex : fixture.interactor.getMesh()->getVerts()) {
        result.emplace_back();
        std::copy_n(vertex->values, Vertex::numElements, result.back().begin());
    }
    return result;
}

}
}
