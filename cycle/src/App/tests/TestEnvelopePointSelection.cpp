#include <algorithm>
#include <array>
#include <cstring>
#include <functional>
#include <iostream>
#include <optional>
#include <set>
#include <unordered_map>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Algo/AutoModeller.h>
#include <Audio/Effects/Equalizer.h>
#include <Audio/Effects/Delay.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>
#include <Inter/CurveReshapeStrategy.h>
#include <Inter/UndoableActions.h>
#include <UI/Panels/Panel.h>
#include <UI/Panels/Texture.h>
#include <UI/Widgets/IconButton.h>
#include <UI/Widgets/RetractableCallout.h>

#include "Support/CycleTestHarness.h"
#include "../CycleLayerGroups.h"
#include "../CycleMeshLibraryConfig.h"
#include "../CycleMorphDocument.h"
#include "../CycleTour.h"
#include "../Directories.h"
#include "../EnvelopeGraphicSource.h"
#include "../GraphicProductsSource.h"
#include "../KeyboardInputHandler.h"
#include "../MeshPresetCatalog.h"
#include "../../Inter/EnvelopeInter2D.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Panels/VertexPropertiesPanel.h"
#include "../../UI/Presentation/EnvelopeCurvePresentation.h"
#include "../../UI/Widgets/Controls/MeshSelector.h"
#include "../../UI/VertexPanels/Envelope2D.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../Updating/VisualDspUpdater.h"
#include "../../Util/CycleEnums.h"

namespace {

using Values = std::array<float, Vertex::numElements>;

struct PanelAccess : Panel {
    static auto texture() { return &PanelAccess::grabTex; }
    static auto verticalMinor() { return &PanelAccess::vertMinorLines; }
    static auto horizontalMinor() { return &PanelAccess::horzMinorLines; }
};

struct InteractionAccess : Interactor {
    using CornerQuery = Vertex* (Interactor::*)(VertCube*, const Vertex2&);

    static auto morph() { return &InteractionAccess::getModPosition; }
    static auto box() { return &InteractionAccess::getCube; }
    static auto transform() { return &InteractionAccess::vertexTransformUndoer; }
    static CornerQuery corner() { return &InteractionAccess::findLinesClosestVertex; }
};

struct Updates final : Updateable::Listener {
    void preUpdateHook(int type) override {
        updates += type == Update;
        reductions += type == ReduceDetail;
        restores += type == RestoreDetail;
    }

    std::uint64_t updates {};
    std::uint64_t reductions {};
    std::uint64_t restores {};
};

struct Hit {
    juce::Point<int> pixel;
    Vertex* vertex {};
    VertCube* cube {};
    int intercept { -1 };
};

struct Fixture {
    Fixture(int group, bool realtime, const char* preset = "Cello.cyc") :
            repo     (harness.getRepo())
        ,   input    (repo.get<EnvelopeInter2D>("EnvelopeInter2D"))
        ,   panel    (repo.get<Envelope2D>("Envelope2D"))
        ,   watch    (repo.get<EditWatcher>("EditWatcher"))
        ,   group    (group)
        ,   realtime (realtime) {
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        CycleMeshLibraryConfig::configure(library);
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
            REQUIRE(repo.get<Document>("Document").open(
                    juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + preset));
            library.setCurrentIndex(group, 0);
            auto& settings = repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::Tool) = Tools::Selector;
            settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
            settings.getGlobalSetting(AppSettings::SnapMode) = 0;
            settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
            settings.getGlobalSetting(AppSettings::CollisionDetection) = 1;
            settings.getGlobalSetting(AppSettings::DrawWave) = 0;
            settings.getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) = 1;
            settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
            for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
                settings.getGlobalSetting(key) = 1;
            }
            canvas = panel.Panel::getComponent();
            REQUIRE(canvas != nullptr);
            canvas->setSize(600, 260);
            panel.getControlsComponent()->setSize(64, 260);
            auto& surface = repo.get<Waveform3D>("Waveform3D");
            surface.Panel::getComponent()->setSize(64, 260);
            repo.get<Spectrum3D>("Spectrum3D").Panel::getComponent()->setSize(64, 260);
            repo.get<SynthAudioSource>("SynthAudioSource").getEqualizer().parameters().setEnabled(false);
            input.switchedEnvelope(group, false, true);
            panel.getZoomPanel()->rect = ZoomRect(0.f, 0.f, 1.4f, 1.f);
            for (const int selected : { LayerGroups::GroupVolume, LayerGroups::GroupPitch,
                                        LayerGroups::GroupScratch }) {
                input.getRast(selected)->setNoiseSeed(713);
            }
            REQUIRE(GraphicProductsSource(repo).prepare(surface.getWindowWidthPixels()).status
                    == GraphicProductsSource::Status::Ready);
            const auto prepared = input.getGraphicSource().prepareCrossSection(
                    repo.getMorphPosition().getMorphPosition(), { 2.5f, 4 });
            REQUIRE(prepared.status == EnvelopeGraphicSource::Status::Ready);
            input.performUpdate(Update);
        }
        auto& texture = panel.*PanelAccess::texture();
        previousTexture = texture;
        handle.rect.setSize(24.f, 24.f);
        if (texture == nullptr) {
            texture = &handle;
        }
        input.clearSelectedAndCurrent();
        input.resetFinalSelection();
        input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        repo.get<Updater>("Updater").setThrottling(false, 0);
        input.getEnvRasterizer()->addListener(&work[0]);
        auto& updater = repo.get<VisualDspUpdater>("VisualDspUpdater");
        const std::array<Updateable*, 4> stages { updater.getTimeProcessor(), updater.getEnvProcessor(),
                                                updater.getFFTProcessor(), updater.getFXProcessor() };
        for (std::size_t index = 0; index < stages.size(); ++index) {
            stages[index]->addListener(&work[index + 1]);
        }
        auto* controls = dynamic_cast<RetractableCallout*>(panel.getComponent(CycleTour::TargSustLoop));
        REQUIRE(controls != nullptr);
        REQUIRE_FALSE(controls->isCollapsed());
        for (auto* child : controls->getChildren()) {
            if (auto* button = dynamic_cast<IconButton*>(child)) {
                buttons.push_back(button);
            }
        }
        REQUIRE(buttons.size() == 2);
        for (auto* vertex : mesh().getVerts()) {
            vertexIds.emplace(vertex, int(vertexIds.size()));
        }
        for (auto* cube : mesh().getCubes()) {
            cubeIds.emplace(cube, int(cubeIds.size()));
        }
        watch.reset();
    }

    ~Fixture() {
        auto& texture = panel.*PanelAccess::texture();
        if (texture == &handle) {
            texture = previousTexture;
        }
    }

    EnvelopeMesh& mesh() { return *input.getCurrentMesh(); }

    int vertexId(const Vertex* vertex) const {
        const auto found = vertexIds.find(vertex);
        return found == vertexIds.end() ? -1 : found->second;
    }

    int cubeId(const VertCube* cube) const {
        const auto found = cubeIds.find(cube);
        return found == cubeIds.end() ? -1 : found->second;
    }

    juce::Point<int> pixel(float x, float y) const {
        return { juce::roundToInt(panel.sx(x)), juce::roundToInt(panel.sy(y)) };
    }

    juce::MouseEvent event(juce::Point<int> position, bool down, int keys = 0) {
        const juce::ModifierKeys modifiers(keys | (down ? juce::ModifierKeys::leftButtonModifier : 0));
        juce::ModifierKeys::currentModifiers = modifiers;
        return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(), modifiers,
                 1.f, 0.f, 0.f, 0.f, 0.f, canvas, canvas, juce::Time(1), position.toFloat(),
                 juce::Time(1), 1, false };
    }

    std::vector<Hit> hits() {
        const auto snapshot = input.rasterizerSnapshot();
        std::vector<Hit> result;
        for (std::size_t index = 0; index < snapshot.intercepts().size(); ++index) {
            const auto& intercept = snapshot.intercepts()[index];
            for (const float y : { 0.03f, 0.97f }) {
                const auto position = pixel(intercept.x, y);
                input.mouseMove(event(position, false));
                auto* vertex = input.state.currentVertex;
                if (vertex == nullptr || input.state.currentCube == nullptr
                        || input.state.mouseFlags[PanelState::WithinReshapeThresh]
                        || input.state.values[PanelState::HighlitCorner] >= 0) {
                    continue;
                }
                const bool seen = std::any_of(result.begin(), result.end(), [vertex](const auto& hit) {
                    return hit.vertex == vertex;
                });
                if (!seen) {
                    result.push_back({ position, vertex, input.state.currentCube, int(index) });
                }
                break;
            }
        }
        return result;
    }

    void click(const Hit& hit, int keys = 0) {
        auto position = hit.pixel;
        for (const auto offset : { juce::Point<int>(), juce::Point<int>(-16, -20),
                                   juce::Point<int>(16, 20), juce::Point<int>(-16, 20) }) {
            position = hit.pixel + offset;
            input.mouseMove(event(position, false, keys));
            if (input.state.currentVertex == hit.vertex
                    && input.state.values[PanelState::HighlitCorner] < 0
                    && !input.state.mouseFlags[PanelState::WithinReshapeThresh]) {
                break;
            }
        }
        REQUIRE(input.state.currentVertex == hit.vertex);
        REQUIRE(input.state.values[PanelState::HighlitCorner] < 0);
        input.mouseDown(event(position, true, keys));
        REQUIRE(input.state.actionState == PanelState::ClickSelecting);
        input.mouseUp(event(position, false, keys));
    }

    void drain() { input.AsyncUIUpdater::handleUpdateNowIfNeeded(); }

    // Observers and the numeric handle texture outlive all repository objects.
    std::array<Updates, 5> work;
    Texture handle;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    EnvelopeInter2D& input;
    Envelope2D& panel;
    EditWatcher& watch;
    const int group;
    const bool realtime;
    juce::Component* canvas {};
    Texture* previousTexture {};
    std::vector<IconButton*> buttons;
    std::unordered_map<const Vertex*, int> vertexIds;
    std::unordered_map<const VertCube*, int> cubeIds;
};

std::vector<Values> values(Fixture& fixture) {
    std::vector<Values> result;
    for (const auto* vertex : fixture.mesh().getVerts()) {
        Values item;
        std::memcpy(item.data(), vertex->values, sizeof(item));
        result.push_back(item);
    }
    return result;
}

void markerSet(juce::MemoryOutputStream& bytes, Fixture& fixture, const std::set<VertCube*>& markers) {
    std::vector<int> ids;
    for (const auto* cube : markers) {
        ids.push_back(fixture.cubeId(cube));
    }
    std::sort(ids.begin(), ids.end());
    bytes.writeInt(int(ids.size()));
    for (const int id : ids) {
        bytes.writeInt(id);
    }
}

juce::String evidenceDirectory(const juce::String& name, bool original) {
    if (name.startsWith("chooser-")) {
        return juce::SystemStats::getEnvironmentVariable(original
                ? "CYCLE_ENVELOPE_CHOOSER_ORIGINAL_DIR" : "CYCLE_ENVELOPE_CHOOSER_EVIDENCE_DIR", {});
    }
    if (name.startsWith("pencil-")) {
        return juce::SystemStats::getEnvironmentVariable(original
                ? "CYCLE_ENVELOPE_PENCIL_ORIGINAL_DIR" : "CYCLE_ENVELOPE_PENCIL_EVIDENCE_DIR", {});
    }
    if (name.startsWith("membership-")) {
        return juce::SystemStats::getEnvironmentVariable(original
                ? "CYCLE_ENVELOPE_MEMBERSHIP_ORIGINAL_DIR" : "CYCLE_ENVELOPE_MEMBERSHIP_EVIDENCE_DIR", {});
    }
    if (name.startsWith("group-")) {
        return juce::SystemStats::getEnvironmentVariable(original
                ? "CYCLE_ENVELOPE_GROUP_ORIGINAL_DIR" : "CYCLE_ENVELOPE_GROUP_EVIDENCE_DIR", {});
    }
    if (name.startsWith("drag-")) {
        return juce::SystemStats::getEnvironmentVariable(original
                ? "CYCLE_ENVELOPE_DRAG_ORIGINAL_DIR" : "CYCLE_ENVELOPE_DRAG_EVIDENCE_DIR", {});
    }
    if (name.startsWith("reshape-")) {
        return juce::SystemStats::getEnvironmentVariable(original
                ? "CYCLE_ENVELOPE_RESHAPE_ORIGINAL_DIR" : "CYCLE_ENVELOPE_RESHAPE_EVIDENCE_DIR", {});
    }
    if (name.startsWith("middle-")) {
        return juce::SystemStats::getEnvironmentVariable(original
                ? "CYCLE_ENVELOPE_MIDDLE_ORIGINAL_DIR" : "CYCLE_ENVELOPE_MIDDLE_EVIDENCE_DIR", {});
    }
    const auto fallback = juce::SystemStats::getEnvironmentVariable(original
            ? "CYCLE_ENVELOPE_SELECTION_ORIGINAL_DIR" : "CYCLE_ENVELOPE_SELECTION_EVIDENCE_DIR", {});
    return name.startsWith("scalar-") ? juce::SystemStats::getEnvironmentVariable(original
            ? "CYCLE_ENVELOPE_SCALAR_ORIGINAL_DIR" : "CYCLE_ENVELOPE_SCALAR_EVIDENCE_DIR", fallback) : fallback;
}

void evidence(Fixture& fixture, const juce::String& name,
              const std::function<int(const VertCube*)>& rawCubeId = {}) {
    INFO(name);
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    bytes.writeInt(fixture.group);
    bytes.writeInt(fixture.realtime);
    bytes.writeInt(int(fixture.mesh().getVerts().size()));
    for (const auto* vertex : fixture.mesh().getVerts()) {
        bytes.writeInt(fixture.vertexId(vertex));
        for (const float value : vertex->values) {
            bytes.writeFloat(value);
        }
        bytes.writeInt(vertex->getNumOwners());
        for (const auto* owner : vertex->owners) {
            bytes.writeInt(fixture.cubeId(owner));
        }
    }
    bytes.writeInt(fixture.mesh().getNumCubes());
    for (const auto* cube : fixture.mesh().getCubes()) {
        bytes.writeInt(fixture.cubeId(cube));
        for (int corner = 0; corner < VertCube::numVerts; ++corner) {
            bytes.writeInt(fixture.vertexId(cube->getVertex(corner)));
        }
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            bytes.writeInt(cube->guideCurveChans[dimension]);
            bytes.writeFloat(cube->guideCurveGains[dimension]);
        }
    }
    const auto& state = fixture.input.state;
    for (const int value : { fixture.vertexId(state.currentVertex), fixture.cubeId(state.currentCube),
                             state.currentIcpt, state.currentFreeVert, state.values[PanelState::CurrentCurve],
                             int(state.actionState) }) {
        bytes.writeInt(value);
    }
    bytes.writeInt(int(fixture.input.getSelected().size()));
    for (const auto* vertex : fixture.input.getSelected()) {
        bytes.writeInt(fixture.vertexId(vertex));
    }
    for (const auto* frames : { &state.singleXY, &state.singleHorz, &state.singleAll, &state.selectedFrame }) {
        bytes.writeInt(int(frames->size()));
        for (const auto& frame : *frames) {
            bytes.writeInt(fixture.vertexId(frame.vert));
            for (const float value : { frame.origin.x, frame.origin.y, frame.lastValid.x, frame.lastValid.y }) {
                bytes.writeFloat(value);
            }
        }
    }
    markerSet(bytes, fixture, fixture.mesh().loopCubes);
    markerSet(bytes, fixture, fixture.mesh().sustainCubes);
    int loop, sustain;
    fixture.input.getEnvRasterizer()->getIndices(loop, sustain);
    bytes.writeInt(loop);
    bytes.writeInt(sustain);
    for (const auto* button : fixture.buttons) {
        bytes.writeInt(button->isApplicable());
        bytes.writeInt(button->isHighlit());
    }
    const auto snapshot = fixture.input.rasterizerSnapshot();
    bytes.writeInt(int(snapshot.intercepts().size()));
    for (const auto& intercept : snapshot.intercepts()) {
        for (const float value : { intercept.x, intercept.y, intercept.shp }) {
            bytes.writeFloat(value);
        }
        bytes.writeInt(rawCubeId ? rawCubeId(intercept.cube) : fixture.cubeId(intercept.cube));
    }
    bytes.writeInt(int(fixture.input.depthVerts.size()));
    for (const auto& point : fixture.input.depthVerts) {
        bytes.writeFloat(point.x);
        bytes.writeFloat(point.y);
        bytes.writeFloat(point.alpha);
        bytes.writeInt(fixture.vertexId(point.vert));
    }
    for (const auto samples : { snapshot.waveX(), snapshot.waveY() }) {
        bytes.writeInt(samples.size());
        for (int index = 0; index < samples.size(); ++index) {
            bytes.writeFloat(samples[index]);
        }
    }
    const auto morph = fixture.repo.getMorphPosition().getMorphPosition();
    const auto interaction = (fixture.input.*InteractionAccess::morph())(true);
    const auto graphical = fixture.input.getEnvRasterizer()->getMorphPosition();
    for (const auto* position : { &morph, &interaction, &graphical }) {
        for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
            bytes.writeFloat((*position)[dimension].getCurrentValue());
            bytes.writeFloat((*position)[dimension].getTargetValue());
        }
    }
    for (const auto* point : { &state.currentMouse, &state.start }) {
        bytes.writeFloat(point->x);
        bytes.writeFloat(point->y);
    }
    const auto bounds = fixture.panel.getViewportBounds();
    const auto& zoom = fixture.panel.getZoomPanel()->rect;
    for (const float value : { float(bounds.width), float(bounds.height), float(bounds.paddingLeft),
                              float(bounds.paddingRight), float(bounds.verticalPadding),
                              zoom.x, zoom.y, zoom.w, zoom.h }) {
        bytes.writeFloat(value);
    }
    for (const bool flag : state.flags) {
        bytes.writeInt(flag);
    }
    for (const bool flag : state.mouseFlags) {
        bytes.writeInt(flag);
    }
    bytes.writeInt(fixture.watch.getHaveEdited());
    bytes.writeInt(fixture.watch.getUndoManager().canUndo());
    bytes.writeInt(fixture.watch.getUndoManager().canRedo());

    auto metadata = std::make_unique<juce::DynamicObject>();
    metadata->setProperty("name", name);
    metadata->setProperty("group", fixture.group);
    metadata->setProperty("realtime", fixture.realtime);
    metadata->setProperty("sha256", juce::SHA256(bytes.getData(), bytes.getDataSize()).toHexString());
    metadata->setProperty("rawPreHookMeaning", "Updateable hooks; direct calcIntercepts is not counted");
    for (std::size_t index = 0; index < fixture.work.size(); ++index) {
        const auto prefix = juce::String("stage") + juce::String(int(index));
        metadata->setProperty(prefix + "Updates", juce::int64(fixture.work[index].updates));
        metadata->setProperty(prefix + "Reductions", juce::int64(fixture.work[index].reductions));
        metadata->setProperty(prefix + "Restores", juce::int64(fixture.work[index].restores));
    }
    auto& guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    metadata->setProperty("guidePreparations", juce::int64(guides.preparationCount()));
    metadata->setProperty("guideWaveforms", juce::int64(guides.waveformPreparationCount()));
    const auto json = juce::JSON::toString(juce::var(metadata.release()), true);
    const auto original = evidenceDirectory(name, true);
    const auto output = evidenceDirectory(name, false);
    for (const auto& path : { original, output }) {
        if (path.isEmpty()) {
            continue;
        }
        const juce::File folder(path);
        REQUIRE(folder.createDirectory().wasOk());
        const auto file = folder.getChildFile(name + ".bin");
        if (path == original && file.existsAsFile()) {
            juce::MemoryBlock previous;
            REQUIRE(file.loadFileAsData(previous));
            REQUIRE(previous.getSize() == bytes.getDataSize());
            const auto* expected = static_cast<const unsigned char*>(previous.getData());
            const auto* actual = static_cast<const unsigned char*>(bytes.getData());
            std::size_t first = 0;
            while (first < previous.getSize() && expected[first] == actual[first]) {
                ++first;
            }
            CAPTURE(first);
            REQUIRE(first == previous.getSize());
        } else {
            REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
            REQUIRE(folder.getChildFile(name + ".json").replaceWithText(json));
        }
    }
    std::cout << "EnvelopeSelectionTrace " << name << " current=" << fixture.vertexId(state.currentVertex)
              << " selected=" << fixture.input.getSelected().size() << " loop=" << loop << " sustain=" << sustain
              << " rawPreHook=" << fixture.work[0].updates << " envStage=" << fixture.work[2].updates
              << " dirty=" << fixture.watch.getHaveEdited() << '\n';
}

void scalarEvidence(Fixture& fixture, VertexPropertiesPanel& inspector, int dimension,
                    double requested, bool valuePhase, const juce::String& name) {
    evidence(fixture, name);
    constexpr std::array<int, Vertex::numElements> targets {
        CycleTour::TargTimeSlider, CycleTour::TargPhsSlider, CycleTour::TargAmpSlider,
        CycleTour::TargKeySlider, CycleTour::TargMorphSlider, CycleTour::TargCrvSlider
    };
    std::array<juce::Slider*, Vertex::numElements> sliders;
    for (std::size_t index = 0; index < targets.size(); ++index) {
        sliders[index] = dynamic_cast<juce::Slider*>(inspector.getComponent(targets[index]));
        REQUIRE(sliders[index] != nullptr);
    }
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    bytes.writeInt(dimension);
    bytes.writeDouble(requested);
    bytes.writeInt(valuePhase);
    bytes.writeInt(sliders[dimension]->getValue() == requested);
    for (const auto* slider : sliders) {
        bytes.writeDouble(slider->getValue());
        bytes.writeInt(slider->isEnabled());
    }
    const auto original = evidenceDirectory(name, true);
    const auto output = evidenceDirectory(name, false);
    for (const auto& path : { original, output }) {
        if (path.isEmpty()) {
            continue;
        }
        const auto file = juce::File(path).getChildFile(name + ".inspector.bin");
        if (path == original && file.existsAsFile()) {
            juce::MemoryBlock previous;
            REQUIRE(file.loadFileAsData(previous));
            REQUIRE(previous.getSize() == bytes.getDataSize());
            REQUIRE(std::memcmp(previous.getData(), bytes.getData(), previous.getSize()) == 0);
        } else {
            REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
        }
    }
    std::cout << "EnvelopeScalarTrace " << name << " requested=" << requested
              << " displayed=" << sliders[dimension]->getValue()
              << " displayAccepted=" << (sliders[dimension]->getValue() == requested) << '\n';
}

int scalarGesture(Fixture& fixture, int dimension, int target, const std::array<double, 2>& requested,
                  const juce::String& prefix) {
    auto& inspector = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
    REQUIRE(inspector.getCurrentInteractor() == &fixture.input);
    auto* slider = dynamic_cast<juce::Slider*>(inspector.getComponent(target));
    REQUIRE(slider != nullptr);
    REQUIRE(slider->isEnabled());
    juce::Array<const juce::UndoableAction*> previous;
    fixture.watch.getUndoManager().getActionsInCurrentTransaction(previous);
    const double initial = slider->getValue();
    scalarEvidence(fixture, inspector, dimension, initial, false, prefix + "-before");
    inspector.sliderDragStarted(slider);
    scalarEvidence(fixture, inspector, dimension, initial, false, prefix + "-down-sync");
    fixture.drain();
    scalarEvidence(fixture, inspector, dimension, initial, false, prefix + "-down-ui");
    int accepted {};
    for (std::size_t index = 0; index < requested.size(); ++index) {
        slider->setValue(requested[index], juce::sendNotificationSync);
        accepted += slider->getValue() == requested[index];
        const auto phase = prefix + "-value" + juce::String(int(index + 1));
        scalarEvidence(fixture, inspector, dimension, requested[index], true, phase + "-sync");
        fixture.drain();
        scalarEvidence(fixture, inspector, dimension, requested[index], true, phase + "-ui");
    }
    inspector.sliderDragEnded(slider);
    scalarEvidence(fixture, inspector, dimension, slider->getValue(), false, prefix + "-release-sync");
    fixture.drain();
    scalarEvidence(fixture, inspector, dimension, slider->getValue(), false, prefix + "-release-ui");
    juce::Array<const juce::UndoableAction*> after;
    fixture.watch.getUndoManager().getActionsInCurrentTransaction(after);
    REQUIRE(after == previous);
    return accepted;
}

std::array<double, 2> horizontalRange(Fixture& fixture) {
    auto* bar = dynamic_cast<juce::ScrollBar*>(fixture.panel.getZoomPanel()->getComponent(true));
    REQUIRE(bar != nullptr);
    return { bar->getCurrentRangeStart(), bar->getCurrentRangeSize() };
}

void viewEvidence(Fixture& fixture, const juce::String& name) {
    evidence(fixture, name);
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    const auto& state = fixture.input.state;
    bytes.writeInt(state.values[PanelState::HighlitCorner]);
    bytes.writeFloat(state.lastMouse.x);
    bytes.writeFloat(state.lastMouse.y);
    const auto& zoom = fixture.panel.getZoomPanel()->rect;
    for (const float value : { zoom.xMinimum, zoom.xMaximum, zoom.yMinimum, zoom.yMaximum }) {
        bytes.writeFloat(value);
    }
    const auto box = fixture.input.finalSelection;
    for (const int value : { box.getX(), box.getY(), box.getWidth(), box.getHeight() }) {
        bytes.writeInt(value);
    }
    bytes.writeInt(int(fixture.input.selectionCorners.size()));
    for (const auto& corner : fixture.input.selectionCorners) {
        bytes.writeFloat(corner.x);
        bytes.writeFloat(corner.y);
    }
    const auto grip = (fixture.panel.*PanelAccess::texture())->rect;
    for (const float value : { grip.getX(), grip.getY(), grip.getWidth(), grip.getHeight() }) {
        bytes.writeFloat(value);
    }
    const auto range = horizontalRange(fixture);
    for (const double value : range) {
        bytes.writeDouble(value);
    }
    const auto original = evidenceDirectory(name, true);
    const auto output = evidenceDirectory(name, false);
    for (const auto& path : { original, output }) {
        if (path.isEmpty()) {
            continue;
        }
        const auto file = juce::File(path).getChildFile(name + ".view.bin");
        if (path == original && file.existsAsFile()) {
            juce::MemoryBlock previous;
            REQUIRE(file.loadFileAsData(previous));
            REQUIRE(previous.getSize() == bytes.getDataSize());
            REQUIRE(std::memcmp(previous.getData(), bytes.getData(), previous.getSize()) == 0);
        } else {
            REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
        }
    }
    const auto snapshot = fixture.input.rasterizerSnapshot();
    std::cout << "EnvelopeMiddleTrace " << name
              << " zoom=" << zoom.x << ',' << zoom.y << ',' << zoom.w << ',' << zoom.h
              << " xmax=" << zoom.xMaximum << " thumb=" << range[0] << ',' << range[1]
              << " current=" << fixture.vertexId(state.currentVertex) << ',' << fixture.cubeId(state.currentCube)
              << " world=" << state.currentMouse.x << ',' << state.currentMouse.y
              << " last=" << state.lastMouse.x << ',' << state.lastMouse.y
              << " box=" << box.toString() << " corners=" << fixture.input.selectionCorners.size()
              << " raw=" << snapshot.waveY().size() << '\n';
}

juce::MouseEvent middleEvent(Fixture& fixture, juce::Point<int> position, juce::Point<int> start, bool held) {
    const juce::ModifierKeys modifiers(held ? juce::ModifierKeys::middleButtonModifier : 0);
    juce::ModifierKeys::currentModifiers = modifiers;
    return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(), modifiers,
             1.f, 0.f, 0.f, 0.f, 0.f, fixture.canvas, fixture.canvas, juce::Time(1), start.toFloat(),
             juce::Time(1), 1, held && position != start };
}

juce::MouseEvent reshapeEvent(Fixture& fixture, juce::Point<int> position, juce::Point<int> start, bool held, int keys) {
    const juce::ModifierKeys modifiers(keys | (held ? juce::ModifierKeys::leftButtonModifier : 0));
    juce::ModifierKeys::currentModifiers = modifiers;
    return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(), modifiers,
             1.f, 0.f, 0.f, 0.f, 0.f, fixture.canvas, fixture.canvas, juce::Time(1), start.toFloat(),
             juce::Time(1), 1, held && position != start };
}

struct ReshapeProbe {
    juce::Point<int> hovered;
    juce::Point<int> pressed;
};

bool ordinaryReshapeTarget(Fixture& fixture) {
    auto* vertex = fixture.input.state.currentVertex;
    if (vertex == nullptr || fixture.input.state.currentCube == nullptr || vertex->getNumOwners() == 0) {
        return false;
    }
    auto* firstOwner = vertex->owners[0];
    return fixture.mesh().loopCubes.count(firstOwner) == 0 && fixture.mesh().sustainCubes.count(firstOwner) == 0;
}

ReshapeProbe reshapeProbe(Fixture& fixture, bool command) {
    const auto snapshot = fixture.input.rasterizerSnapshot();
    const auto waveX = snapshot.waveX();
    const auto waveY = snapshot.waveY();
    const int keys = command ? juce::ModifierKeys::commandModifier : 0;
    for (int index = 1; index < waveX.size() - 1; index += 3) {
        if (waveX[index] < 0.03f || waveX[index] > 0.95f) {
            continue;
        }
        const auto hovered = fixture.pixel(waveX[index], waveY[index]).translated(0, command ? 24 : 0);
        fixture.input.mouseMove(fixture.event(hovered, false, keys));
        if (!ordinaryReshapeTarget(fixture) || fixture.input.isCurrentVertexHit(hovered)
                || fixture.input.state.values[PanelState::HighlitCorner] >= 0
                || (!command && !fixture.input.state.mouseFlags[PanelState::WithinReshapeThresh])) {
            continue;
        }
        const auto pressed = hovered.translated(13, 0);
        fixture.input.mouseMove(fixture.event(pressed, false, keys));
        const auto& state = fixture.input.state;
        const bool admitted = ordinaryReshapeTarget(fixture)
                && CurveReshapeStrategy::frame(snapshot.curves(), snapshot.intercepts(), state.currentIcpt,
                        snapshot.paddingSize(), state.currentVertex->values[Vertex::Phase],
                        state.currentVertex->values[Vertex::Amp]).has_value();
        fixture.input.mouseMove(fixture.event(hovered, false, keys));
        if (admitted && (command || !fixture.input.isCurrentVertexHit(pressed))) {
            return { hovered, pressed };
        }
    }
    FAIL("Real Cello must expose an ordinary non-vertex Envelope Curve entry");
    return {};
}

void reshapeEvidence(Fixture& fixture, Vertex* written, VertCube* cube,
                     juce::Point<int> pixel, int keys, const juce::String& name) {
    evidence(fixture, name);
    const auto snapshot = fixture.input.rasterizerSnapshot();
    const auto& state = fixture.input.state;
    const auto frame = written != nullptr ? CurveReshapeStrategy::frame(snapshot.curves(), snapshot.intercepts(),
            state.currentIcpt, snapshot.paddingSize(), written->values[Vertex::Phase], written->values[Vertex::Amp])
            : std::nullopt;
    auto* scaleCorner = cube != nullptr
            ? (fixture.input.*InteractionAccess::corner())(cube, state.currentMouse) : nullptr;
    const auto targets = fixture.input.getVerticesToMove(cube, written);
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    bytes.writeInt(pixel.x);
    bytes.writeInt(pixel.y);
    bytes.writeInt(keys);
    bytes.writeInt(fixture.vertexId(written));
    bytes.writeInt(fixture.cubeId(cube));
    bytes.writeInt(fixture.vertexId(scaleCorner));
    bytes.writeInt(targets.size());
    for (auto* vertex : targets) {
        bytes.writeInt(fixture.vertexId(vertex));
    }
    bytes.writeInt(frame.has_value());
    if (frame) {
        bytes.writeInt(frame->curveIndex);
        bytes.writeFloat(frame->controlY);
        bytes.writeFloat(frame->scaleY);
    }
    bytes.writeFloat(fixture.input.getDragMovementScale(cube));
    // EnvRasterizer has no detail-state API; its inherited performUpdate handles
    // Update only. Preserve unavailable explicitly, not a synthesized false flag.
    bytes.writeInt(-1);
    auto& updater = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
    for (auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(), updater.getFFTProcessor(), updater.getFXProcessor() }) {
        const auto* detail = dynamic_cast<const DynamicDetailUpdateable*>(stage);
        REQUIRE(detail != nullptr);
        bytes.writeInt(detail->isDetailReduced());
    }
    bytes.writeInt(fixture.input.isCurrentMeshActive());
    for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
        bytes.writeInt(fixture.repo.get<Settings>("Settings").getGlobalSettingValue(key));
    }
    const auto& zoom = fixture.panel.getZoomPanel()->rect;
    for (const float value : { zoom.xMinimum, zoom.xMaximum, zoom.yMinimum, zoom.yMaximum }) {
        bytes.writeFloat(value);
    }
    for (const auto& path : { evidenceDirectory(name, true), evidenceDirectory(name, false) }) {
        if (path.isEmpty()) {
            continue;
        }
        const auto file = juce::File(path).getChildFile(name + ".reshape.bin");
        if (path == evidenceDirectory(name, true) && file.existsAsFile()) {
            juce::MemoryBlock previous;
            REQUIRE(file.loadFileAsData(previous));
            REQUIRE(previous.getSize() == bytes.getDataSize());
            REQUIRE(std::memcmp(previous.getData(), bytes.getData(), previous.getSize()) == 0);
        } else {
            REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
        }
    }
    std::cout << "EnvelopeReshapeRecipe " << name << " written=" << fixture.vertexId(written)
              << " cube=" << fixture.cubeId(cube) << " scaleCorner=" << fixture.vertexId(scaleCorner)
              << " targets=" << targets.size() << " frame=" << (frame ? frame->curveIndex : -1)
              << " controlY=" << (frame ? frame->controlY : 0.f) << " scaleY=" << (frame ? frame->scaleY : 0.f)
              << " dragScale=" << fixture.input.getDragMovementScale(cube)
              << " rawDetail=not-exposed" << '\n';
}

void reshapeTwice(Fixture& fixture, const ReshapeProbe& probe, bool command, const juce::String& prefix,
                  bool horizontalOnly = false, bool marker = false) {
    const int keys = command ? juce::ModifierKeys::commandModifier : 0;
    const auto before = values(fixture);
    const auto dirty = fixture.watch.getHaveEdited();
    juce::Array<const juce::UndoableAction*> prior;
    fixture.watch.getUndoManager().getActionsInCurrentTransaction(prior);
    const auto guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
    const auto bakes = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount();
    const auto copies = MeshOperationDiagnostics::counts();
    fixture.input.mouseMove(fixture.event(probe.hovered, false, keys));
    reshapeEvidence(fixture, fixture.input.state.currentVertex, fixture.input.state.currentCube,
            probe.hovered, keys, prefix + "-before");
    fixture.input.mouseDown(reshapeEvent(fixture, probe.pressed, probe.pressed, true, keys));
    REQUIRE(fixture.input.state.actionState == PanelState::ReshapingCurve);
    auto* written = fixture.input.state.currentVertex;
    auto* cube = fixture.input.state.currentCube;
    REQUIRE(written != nullptr);
    REQUIRE(cube != nullptr);
    const auto snapshot = fixture.input.rasterizerSnapshot();
    const auto frame = CurveReshapeStrategy::frame(snapshot.curves(), snapshot.intercepts(),
            fixture.input.state.currentIcpt, snapshot.paddingSize(), written->values[Vertex::Phase], written->values[Vertex::Amp]);
    REQUIRE(frame.has_value());
    const int towardControl = fixture.input.state.start.y < frame->controlY ? -1 : 1;
    const int direction = written->values[Vertex::Curve] < 0.5f ? towardControl : -towardControl;
    REQUIRE(values(fixture) == before);
    reshapeEvidence(fixture, written, cube, probe.pressed, keys, prefix + "-down");
    auto current = probe.pressed;
    int move {};
    for (const int distance : { 2, 5 }) {
        current = probe.pressed.translated(horizontalOnly ? distance : 0, horizontalOnly ? 0 : direction * distance);
        fixture.input.mouseDrag(reshapeEvent(fixture, current, probe.pressed, true, keys));
        REQUIRE(fixture.input.state.currentVertex == written);
        REQUIRE(fixture.input.state.currentCube == cube);
        REQUIRE(fixture.input.getSelected() == std::vector<Vertex*> { written });
        const auto after = values(fixture);
        for (std::size_t index = 0; index < after.size(); ++index) {
            for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                if (dimension != Vertex::Curve && (!marker || dimension != Vertex::Amp)) {
                    REQUIRE(after[index][dimension] == before[index][dimension]);
                }
            }
        }
        if (horizontalOnly) {
            REQUIRE(after == before);
        }
        if (marker) {
            // SimpleBass's valid Curve edit is overwritten by the subsequent
            // marker synchronization. Net equality is not a missing-frame no-op.
            REQUIRE(fixture.input.state.flags[PanelState::DidIncrementalMeshChange]);
            REQUIRE(fixture.input.state.flags[PanelState::LoweredRes]);
            REQUIRE(after == before);
        }
        const auto phase = prefix + "-move" + juce::String(++move);
        reshapeEvidence(fixture, written, cube, current, keys, phase + "-sync");
        fixture.drain();
        reshapeEvidence(fixture, written, cube, current, keys, phase + "-ui");
    }
    const auto shaped = values(fixture);
    if (!marker && !horizontalOnly) {
        REQUIRE(shaped != before);
    }
    fixture.input.mouseUp(reshapeEvent(fixture, current, probe.pressed, false, keys));
    reshapeEvidence(fixture, written, cube, current, keys, prefix + "-release-sync");
    fixture.drain();
    reshapeEvidence(fixture, written, cube, current, keys, prefix + "-release-ui");
    juce::Array<const juce::UndoableAction*> after;
    fixture.watch.getUndoManager().getActionsInCurrentTransaction(after);
    REQUIRE(after == prior);
    REQUIRE(fixture.watch.getHaveEdited() == dirty);
    REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == guides);
    REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount() == bakes);
    const auto diagnostics = MeshOperationDiagnostics::counts();
    REQUIRE(diagnostics.deepMeshCopies == copies.deepMeshCopies);
    REQUIRE(diagnostics.jsonWrites == copies.jsonWrites);
    REQUIRE(diagnostics.xmlWrites == copies.xmlWrites);
    std::cout << "EnvelopeReshapeCompletion " << prefix << " netChanged=" << (shaped != before)
              << " originalDirty=" << fixture.watch.getHaveEdited() << " actions=" << after.size()
              << " rawDetail=not-exposed" << '\n';
}

ResponsiveUndoableAction& priorDelayAction(Fixture& fixture) {
    auto& parameters = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* knob = parameters.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(knob != nullptr);
    parameters.sliderDragStarted(knob);
    knob->setValue(knob->getValue() < 0.5 ? 0.73 : 0.21, juce::dontSendNotification);
    parameters.sliderValueChanged(knob);
    parameters.sliderDragEnded(knob);
    parameters.handleUpdateNowIfNeeded();
    juce::Array<const juce::UndoableAction*> actions;
    fixture.watch.getUndoManager().getActionsInCurrentTransaction(actions);
    REQUIRE(actions.size() == 1);
    auto* action = const_cast<ResponsiveUndoableAction*>(dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst()));
    REQUIRE(action != nullptr);
    action->handleUpdateNowIfNeeded();
    return *action;
}

struct DragNotifications final : InteractorListener {
    struct Event {
        bool focus {};
        int current { -1 };
        int selected {};
        int frames {};
        Values values {};
    };

    explicit DragNotifications(Fixture& fixture, bool focusedFrames = false) :
            fixture       (fixture)
        ,   focusedFrames (focusedFrames) {
        fixture.input.addListener(this);
    }

    ~DragNotifications() override { fixture.input.removeListener(this); }

    void selectionChanged(Mesh*, const std::vector<VertexFrame>& frames) override {
        record(false, int(frames.size()));
    }

    void focusGained(Interactor*) override {
        record(true, focusedFrames ? int(fixture.input.state.selectedFrame.size()) : 0);
    }

    void record(bool focus, int frames) {
        auto* vertex = fixture.input.state.currentVertex;
        Event event { focus, fixture.vertexId(vertex), int(fixture.input.getSelected().size()), frames, {} };
        if (vertex != nullptr) {
            std::memcpy(event.values.data(), vertex->values, sizeof(event.values));
        }
        events.push_back(event);
    }

    Fixture& fixture;
    bool focusedFrames;
    std::vector<Event> events;
};

struct DragRecipe {
    Hit cached;
    juce::Point<int> pressed;
    MeshOperationDiagnostics::Counts baseline;
    DragNotifications& notifications;
};

void dragEvidence(Fixture& fixture, const DragRecipe& recipe, juce::Point<int> pixel, int keys,
                  const juce::String& name) {
    evidence(fixture, name);
    juce::MemoryOutputStream bytes;
    bytes.writeInt(2);
    for (const int value : { pixel.x, pixel.y, recipe.pressed.x, recipe.pressed.y, keys,
                             fixture.vertexId(recipe.cached.vertex), fixture.cubeId(recipe.cached.cube) }) {
        bytes.writeInt(value);
    }
    for (const int key : { AppSettings::SnapMode, AppSettings::LinkYellow, AppSettings::LinkRed,
                           AppSettings::LinkBlue }) {
        bytes.writeInt(fixture.repo.get<Settings>("Settings").getGlobalSettingValue(key));
    }
    const auto& state = fixture.input.state;
    bytes.writeFloat(state.lastMouse.x);
    bytes.writeFloat(state.lastMouse.y);
    const auto limits = fixture.input.getVertexPhaseLimits(state.currentVertex);
    bytes.writeFloat(limits.getStart());
    bytes.writeFloat(limits.getEnd());
    const auto sliding = fixture.input.getLinesToSlideOnSingleSelect();
    bytes.writeInt(int(sliding.size()));
    for (auto* cube : sliding) {
        bytes.writeInt(fixture.cubeId(cube));
    }
    bytes.writeInt(int(state.singleAll.size()));
    for (const auto& frame : state.singleAll) {
        const auto range = fixture.input.getVertexPhaseLimits(frame.vert);
        bytes.writeInt(fixture.vertexId(frame.vert));
        bytes.writeFloat(range.getStart());
        bytes.writeFloat(range.getEnd());
    }
    bytes.writeInt(int(recipe.notifications.events.size()));
    for (const auto& event : recipe.notifications.events) {
        bytes.writeInt(event.focus);
        bytes.writeInt(event.current);
        bytes.writeInt(event.selected);
        bytes.writeInt(event.frames);
        for (const float value : event.values) {
            bytes.writeFloat(value);
        }
    }
    bytes.writeInt(-1);
    auto& updater = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
    for (auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(),
                         updater.getFFTProcessor(), updater.getFXProcessor() }) {
        const auto* detail = dynamic_cast<const DynamicDetailUpdateable*>(stage);
        REQUIRE(detail != nullptr);
        bytes.writeInt(detail->isDetailReduced());
    }
    bytes.writeInt(fixture.input.isCurrentMeshActive());
    const auto counts = MeshOperationDiagnostics::counts();
    bytes.writeInt(MeshOperationDiagnostics::enabled());
    for (const auto value : { counts.vertexCopies - recipe.baseline.vertexCopies,
                              counts.ownerEntriesCopied - recipe.baseline.ownerEntriesCopied,
                              counts.deepMeshCopies - recipe.baseline.deepMeshCopies,
                              counts.jsonWrites - recipe.baseline.jsonWrites,
                              counts.xmlWrites - recipe.baseline.xmlWrites }) {
        bytes.writeInt64(juce::int64(value));
    }
    bytes.writeInt(int((fixture.panel.*PanelAccess::verticalMinor()).size()));
    bytes.writeInt(int((fixture.panel.*PanelAccess::horizontalMinor()).size()));
    const auto original = evidenceDirectory(name, true);
    for (const auto& path : { original, evidenceDirectory(name, false) }) {
        if (path.isEmpty()) {
            continue;
        }
        const auto file = juce::File(path).getChildFile(name + ".drag.bin");
        if (path == original && file.existsAsFile()) {
            juce::MemoryBlock previous;
            REQUIRE(file.loadFileAsData(previous));
            REQUIRE(previous.getSize() == bytes.getDataSize());
            REQUIRE(std::memcmp(previous.getData(), bytes.getData(), previous.getSize()) == 0);
        } else {
            REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
        }
    }
    std::cout << "EnvelopeDragRecipe " << name << " pixel=" << pixel.x << ',' << pixel.y
              << " keys=" << keys << " cached=" << fixture.vertexId(recipe.cached.vertex)
              << " limits=" << limits.getStart() << ',' << limits.getEnd()
              << " sliding=" << sliding.size() << " xy=" << state.singleXY.size()
              << " horizontal=" << state.singleHorz.size()
              << " notifications=" << recipe.notifications.events.size()
              << " vertexCopies=" << counts.vertexCopies - recipe.baseline.vertexCopies
              << " ownersCopied=" << counts.ownerEntriesCopied - recipe.baseline.ownerEntriesCopied
              << " rawDetail=not-exposed" << '\n';
}

ResponsiveUndoableAction& transformAction(Fixture& fixture) {
    juce::Array<const juce::UndoableAction*> actions;
    fixture.watch.getUndoManager().getActionsInCurrentTransaction(actions);
    REQUIRE(actions.size() == 1);
    const auto* action = dynamic_cast<const TransformVerticesAction*>(actions.getFirst());
    REQUIRE(action != nullptr);
    return *const_cast<TransformVerticesAction*>(action);
}

void dragTwice(Fixture& fixture, const Hit& cached, const Hit& pressed,
               const std::array<juce::Point<int>, 2>& positions, const std::array<int, 2>& keys,
               const juce::String& prefix, bool priorDelay) {
    auto& delay = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay().parameters();
    const double originalDelay = delay.commandValue(CycDelay::Feedback);
    auto* prior = priorDelay ? &priorDelayAction(fixture) : nullptr;
    const double editedDelay = delay.commandValue(CycDelay::Feedback);
    const auto before = values(fixture);
    const auto diagnostics = MeshOperationDiagnostics::counts();
    DragNotifications notifications(fixture);
    const DragRecipe recipe { cached, pressed.pixel, diagnostics, notifications };
    fixture.input.mouseMove(fixture.event(cached.pixel, false));
    REQUIRE(fixture.input.state.currentVertex == cached.vertex);
    dragEvidence(fixture, recipe, cached.pixel, 0, prefix + "-before");
    fixture.input.mouseDown(reshapeEvent(fixture, pressed.pixel, pressed.pixel, true, 0));
    REQUIRE(fixture.input.state.actionState == PanelState::ClickSelecting);
    REQUIRE(fixture.input.state.currentVertex == pressed.vertex);
    REQUIRE(fixture.input.state.currentCube == pressed.cube);
    REQUIRE(values(fixture) == before);
    dragEvidence(fixture, recipe, pressed.pixel, 0, prefix + "-down");
    for (std::size_t index = 0; index < positions.size(); ++index) {
        fixture.input.mouseDrag(reshapeEvent(fixture, positions[index], pressed.pixel, true, keys[index]));
        REQUIRE(fixture.input.state.actionState == PanelState::DraggingVertex);
        REQUIRE(fixture.input.state.currentVertex == pressed.vertex);
        REQUIRE(fixture.input.state.currentCube == pressed.cube);
        const auto phase = prefix + "-move" + juce::String(int(index + 1));
        dragEvidence(fixture, recipe, positions[index], keys[index], phase + "-sync");
        fixture.drain();
        dragEvidence(fixture, recipe, positions[index], keys[index], phase + "-ui");
    }
    const auto moved = values(fixture);
    REQUIRE(moved != before);
    fixture.input.mouseUp(reshapeEvent(fixture, positions.back(), pressed.pixel, false, keys.back()));
    dragEvidence(fixture, recipe, positions.back(), keys.back(), prefix + "-release-sync");
    fixture.drain();
    dragEvidence(fixture, recipe, positions.back(), keys.back(), prefix + "-release-ui");
    REQUIRE(values(fixture) == moved);
    auto& action = transformAction(fixture);
    action.handleUpdateNowIfNeeded();
    dragEvidence(fixture, recipe, positions.back(), keys.back(), prefix + "-release-action");
    fixture.watch.undo();
    REQUIRE(values(fixture) == before);
    dragEvidence(fixture, recipe, positions.back(), keys.back(), prefix + "-undo-sync");
    action.handleUpdateNowIfNeeded();
    dragEvidence(fixture, recipe, positions.back(), keys.back(), prefix + "-undo-action");
    if (prior != nullptr) {
        REQUIRE(fixture.watch.getUndoManager().canUndo());
        REQUIRE(delay.commandValue(CycDelay::Feedback) == editedDelay);
        fixture.watch.undo();
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        prior->handleUpdateNowIfNeeded();
        REQUIRE(delay.commandValue(CycDelay::Feedback) == originalDelay);
        REQUIRE(values(fixture) == before);
        dragEvidence(fixture, recipe, positions.back(), keys.back(), prefix + "-undo-delay-action");
        fixture.watch.redo();
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        prior->handleUpdateNowIfNeeded();
        REQUIRE(delay.commandValue(CycDelay::Feedback) == editedDelay);
        REQUIRE(values(fixture) == before);
        dragEvidence(fixture, recipe, positions.back(), keys.back(), prefix + "-redo-delay-action");
    }
    fixture.watch.redo();
    REQUIRE(values(fixture) == moved);
    dragEvidence(fixture, recipe, positions.back(), keys.back(), prefix + "-redo-sync");
    action.handleUpdateNowIfNeeded();
    dragEvidence(fixture, recipe, positions.back(), keys.back(), prefix + "-redo-action");
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == diagnostics.deepMeshCopies);
    REQUIRE(after.jsonWrites == diagnostics.jsonWrites);
    REQUIRE(after.xmlWrites == diagnostics.xmlWrites);
}

// Read the original persistent collider without replacing its validator or
// changing production visibility. The Time characterization uses this boundary.
template<class Tag, typename Tag::Type Member>
struct GroupPrivateRead {
    friend typename Tag::Type groupMember(Tag) { return Member; }
};

struct GroupSelectedLines {
    using Type = std::set<VertCube*> CollisionDetector::*;
    friend Type groupMember(GroupSelectedLines);
};

struct GroupComparisonCount {
    using Type = int CollisionDetector::*;
    friend Type groupMember(GroupComparisonCount);
};

template struct GroupPrivateRead<GroupSelectedLines, &CollisionDetector::selectedLines>;
template struct GroupPrivateRead<GroupComparisonCount, &CollisionDetector::numMeshCubes>;

juce::MouseEvent groupEvent(Fixture& fixture, juce::Point<int> position, juce::Point<int> pressed,
                            int buttons, int keys = 0) {
    const juce::ModifierKeys modifiers(buttons | keys);
    juce::ModifierKeys::currentModifiers = modifiers;
    return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(), modifiers,
             1.f, 0.f, 0.f, 0.f, 0.f, fixture.canvas, fixture.canvas, juce::Time(1), pressed.toFloat(),
             juce::Time(1), 1, position != pressed };
}

struct GroupPivotInput {
    int vertex;
    int cube;
    bool time;
};

struct GroupRecipe {
    juce::Point<int> pressed;
    int edge { -1 };
    std::vector<GroupPivotInput> pivots;
    MeshOperationDiagnostics::Counts baseline;
    DragNotifications& notifications;
};

std::vector<GroupPivotInput> groupPivotInputs(Fixture& fixture) {
    std::vector<GroupPivotInput> result;
    for (auto* vertex : fixture.input.getSelected()) {
        auto* cube = fixture.input.getClosestLine(vertex);
        bool time {};
        bool red {};
        bool blue {};
        if (cube != nullptr) {
            cube->getPoles(vertex, time, red, blue);
        }
        result.push_back({ fixture.vertexId(vertex), fixture.cubeId(cube), time });
    }
    return result;
}

void groupEvidence(Fixture& fixture, const GroupRecipe& recipe, juce::Point<int> pixel,
                   int buttons, int keys, const juce::String& name) {
    evidence(fixture, name);
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    const auto& state = fixture.input.state;
    for (const int value : { pixel.x, pixel.y, recipe.pressed.x, recipe.pressed.y, buttons, keys,
                             recipe.edge, state.values[PanelState::HighlitCorner], state.values[PanelState::CurrentPivot] }) {
        bytes.writeInt(value);
    }
    for (const int key : { AppSettings::SelectWithRight, AppSettings::LinkYellow,
                           AppSettings::LinkRed, AppSettings::LinkBlue }) {
        bytes.writeInt(fixture.repo.get<Settings>("Settings").getGlobalSettingValue(key));
    }
    bytes.writeFloat(state.lastMouse.x);
    bytes.writeFloat(state.lastMouse.y);
    for (const auto bounds : { fixture.input.selection, fixture.input.finalSelection }) {
        for (const int value : { bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight() }) {
            bytes.writeInt(value);
        }
    }
    const auto& corners = fixture.input.selectionCorners;
    for (const auto* points : { &corners, &state.cornersStart, &state.pivots }) {
        bytes.writeInt(int(points->size()));
        for (const auto& point : *points) {
            bytes.writeFloat(point.x);
            bytes.writeFloat(point.y);
        }
    }
    const auto grip = (fixture.panel.*PanelAccess::texture())->rect;
    for (const float value : { grip.getX(), grip.getY(), grip.getWidth(), grip.getHeight() }) {
        bytes.writeFloat(value);
    }
    bytes.writeInt(int(recipe.pivots.size()));
    for (const auto& input : recipe.pivots) {
        bytes.writeInt(input.vertex);
        bytes.writeInt(input.cube);
        bytes.writeInt(input.time);
    }
    bytes.writeInt(int(state.selectedFrame.size()));
    for (const auto& frame : state.selectedFrame) {
        const auto limits = fixture.input.getVertexPhaseLimits(frame.vert);
        bytes.writeInt(fixture.vertexId(frame.vert));
        bytes.writeFloat(limits.getStart());
        bytes.writeFloat(limits.getEnd());
    }
    bytes.writeInt(int(recipe.notifications.events.size()));
    for (const auto& event : recipe.notifications.events) {
        bytes.writeInt(event.focus);
        bytes.writeInt(event.current);
        bytes.writeInt(event.selected);
        bytes.writeInt(event.frames);
        for (const float value : event.values) {
            bytes.writeFloat(value);
        }
    }
    auto& collider = fixture.input.getCollisionDetector();
    std::vector<int> selectedLines;
    for (auto* cube : collider.*groupMember(GroupSelectedLines {})) {
        selectedLines.push_back(fixture.cubeId(cube));
    }
    std::sort(selectedLines.begin(), selectedLines.end());
    bytes.writeInt(int(selectedLines.size()));
    for (const int cube : selectedLines) {
        bytes.writeInt(cube);
    }
    bytes.writeInt(collider.*groupMember(GroupComparisonCount {}));
    bytes.writeInt(-1);
    auto& updater = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
    for (auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(),
                         updater.getFFTProcessor(), updater.getFXProcessor() }) {
        const auto* detail = dynamic_cast<const DynamicDetailUpdateable*>(stage);
        REQUIRE(detail != nullptr);
        bytes.writeInt(detail->isDetailReduced());
    }
    bytes.writeInt(fixture.input.isCurrentMeshActive());
    const auto counts = MeshOperationDiagnostics::counts();
    bytes.writeInt(MeshOperationDiagnostics::enabled());
    for (const auto value : { counts.vertexCopies - recipe.baseline.vertexCopies,
                              counts.ownerEntriesCopied - recipe.baseline.ownerEntriesCopied,
                              counts.deepMeshCopies - recipe.baseline.deepMeshCopies,
                              counts.jsonWrites - recipe.baseline.jsonWrites,
                              counts.xmlWrites - recipe.baseline.xmlWrites }) {
        bytes.writeInt64(juce::int64(value));
    }
    const auto original = evidenceDirectory(name, true);
    for (const auto& path : { original, evidenceDirectory(name, false) }) {
        if (path.isEmpty()) {
            continue;
        }
        const auto file = juce::File(path).getChildFile(name + ".group.bin");
        if (path == original && file.existsAsFile()) {
            juce::MemoryBlock previous;
            REQUIRE(file.loadFileAsData(previous));
            REQUIRE(previous.getSize() == bytes.getDataSize());
            REQUIRE(std::memcmp(previous.getData(), bytes.getData(), previous.getSize()) == 0);
        } else {
            REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
        }
    }
    std::set<Vertex*> uniqueFrames;
    for (const auto& frame : state.selectedFrame) {
        uniqueFrames.insert(frame.vert);
    }
    std::cout << "EnvelopeGroupRecipe " << name << " edge=" << recipe.edge
              << " highlit=" << state.values[PanelState::HighlitCorner]
              << " selected=" << fixture.input.getSelected().size() << " frames=" << state.selectedFrame.size()
              << " aliases=" << state.selectedFrame.size() - uniqueFrames.size()
              << " colliderLines=" << selectedLines.size()
              << " colliderComparisons=" << collider.*groupMember(GroupComparisonCount {})
              << " notifications=" << recipe.notifications.events.size()
              << " changed=" << state.flags[PanelState::DidMeshChange]
              << " vertexCopies=" << counts.vertexCopies - recipe.baseline.vertexCopies
              << " rawDetail=not-exposed" << '\n';
}

void selectGroup(Fixture& fixture) {
    fixture.input.deselectAll();
    const auto hits = fixture.hits();
    REQUIRE(hits.size() >= 3);
    for (const std::size_t index : { std::size_t(0), hits.size() / 2, hits.size() - 1 }) {
        fixture.click(hits[index], fixture.input.getSelected().empty() ? 0 : juce::ModifierKeys::shiftModifier);
    }
    REQUIRE(fixture.input.getSelected().size() == 3);
    REQUIRE(fixture.input.selectionCorners.size() == 4);
    fixture.drain();
    fixture.watch.reset();
}

juce::Point<int> groupHandle(Fixture& fixture, int edge) {
    const auto& corners = fixture.input.selectionCorners;
    REQUIRE(corners.size() == 4);
    if (edge == 4) {
        return fixture.input.finalSelection.getCentre();
    }
    const auto midpoint = (corners[std::size_t(edge)] + corners[std::size_t((edge + 1) % 4)]) * 0.5f;
    return { juce::roundToInt(midpoint.x), juce::roundToInt(midpoint.y) };
}

void groupColliderWarmup(Fixture& fixture, int warmup) {
    const auto original = values(fixture);
    if (warmup == 1) {
        fixture.input.deselectAll();
        const auto hits = fixture.hits();
        REQUIRE_FALSE(hits.empty());
        const auto hit = hits.front();
        fixture.input.mouseMove(fixture.event(hit.pixel, false));
        const auto before = values(fixture);
        fixture.input.mouseDown(reshapeEvent(fixture, hit.pixel, hit.pixel, true, 0));
        REQUIRE(fixture.input.state.actionState == PanelState::ClickSelecting);
        fixture.input.mouseDrag(reshapeEvent(fixture, hit.pixel.translated(1, 0), hit.pixel, true, 0));
        fixture.input.mouseUp(reshapeEvent(fixture, hit.pixel.translated(1, 0), hit.pixel, false, 0));
        fixture.drain();
        if (values(fixture) != before) {
            auto& action = transformAction(fixture);
            action.handleUpdateNowIfNeeded();
            fixture.watch.undo();
            action.handleUpdateNowIfNeeded();
            REQUIRE(values(fixture) == before);
        }
    } else if (warmup == 2) {
        auto& inspector = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
        inspector.focusGained(&fixture.input);
        auto* slider = dynamic_cast<juce::Slider*>(inspector.getComponent(CycleTour::TargAmpSlider));
        REQUIRE(slider != nullptr);
        const double before = slider->getValue();
        slider->setValue(before < 0.99 ? before + 0.001 : before - 0.001, juce::sendNotificationSync);
        slider->setValue(before, juce::sendNotificationSync);
        fixture.drain();
    }
    if (warmup != 0) {
        selectGroup(fixture);
    }
    // Restoring an inspector average need not restore each authored corner.
    // Each pressure recipe captures its actual post-warmup geometry as baseline.
    std::cout << "EnvelopeGroupWarmup kind=" << warmup
              << " restoredAllCoordinates=" << (values(fixture) == original) << '\n';
}

void groupHandleTwice(Fixture& fixture, int edge, bool centred, bool pressure,
                      const juce::String& prefix, bool priorDelay = false,
                      int verticalStep = -5, bool requireExternalCompletion = false) {
    auto& delay = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay().parameters();
    const double originalDelay = delay.commandValue(CycDelay::Feedback);
    auto* prior = priorDelay ? &priorDelayAction(fixture) : nullptr;
    const double editedDelay = delay.commandValue(CycDelay::Feedback);
    const auto before = values(fixture);
    const auto start = groupHandle(fixture, edge);
    const int keys = centred ? juce::ModifierKeys::commandModifier : 0;
    const auto pivots = groupPivotInputs(fixture);
    DragNotifications notifications(fixture, true);
    const GroupRecipe recipe { start, edge, pivots, MeshOperationDiagnostics::counts(), notifications };
    fixture.input.mouseMove(groupEvent(fixture, start, start, 0, keys));
    REQUIRE(fixture.input.state.values[PanelState::HighlitCorner] == edge);
    groupEvidence(fixture, recipe, start, 0, keys, prefix + "-before");
    fixture.input.mouseDown(groupEvent(fixture, start, start, juce::ModifierKeys::leftButtonModifier, keys));
    REQUIRE(fixture.input.state.actionState == PanelState::DraggingCorner);
    REQUIRE(values(fixture) == before);
    std::set<Vertex*> initialFrame;
    for (const auto& frame : fixture.input.state.selectedFrame) {
        initialFrame.insert(frame.vert);
    }
    groupEvidence(fixture, recipe, start, juce::ModifierKeys::leftButtonModifier, keys, prefix + "-down");
    auto current = start;
    for (int move = 1; move <= 2; ++move) {
        const auto previous = requireExternalCompletion ? values(fixture) : std::vector<Values> {};
        current = start.translated((pressure ? 240 : 7) * move, (pressure ? 14 : verticalStep) * move);
        fixture.input.mouseDrag(groupEvent(fixture, current, start, juce::ModifierKeys::leftButtonModifier, keys));
        REQUIRE(fixture.input.state.actionState == PanelState::DraggingCorner);
        if (requireExternalCompletion) {
            const auto after = values(fixture);
            int outsideChanges {};
            int outsideAmpChanges {};
            for (std::size_t index = 0; index < after.size(); ++index) {
                if (initialFrame.count(fixture.mesh().getVerts()[index]) != 0) {
                    continue;
                }
                for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                    if (after[index][dimension] != previous[index][dimension]) {
                        ++outsideChanges;
                        outsideAmpChanges += dimension == Vertex::Amp;
                    }
                }
            }
            REQUIRE(outsideAmpChanges > 0);
            std::cout << "EnvelopeGroupExternalCompletion " << prefix << " move=" << move
                      << " changedScalars=" << outsideChanges << " changedAmp=" << outsideAmpChanges << '\n';
        }
        const auto phase = prefix + "-move" + juce::String(move);
        groupEvidence(fixture, recipe, current, juce::ModifierKeys::leftButtonModifier, keys, phase + "-sync");
        fixture.drain();
        groupEvidence(fixture, recipe, current, juce::ModifierKeys::leftButtonModifier, keys, phase + "-ui");
    }
    const auto moved = values(fixture);
    fixture.input.mouseUp(groupEvent(fixture, current, start, 0, keys));
    groupEvidence(fixture, recipe, current, 0, keys, prefix + "-release-sync");
    fixture.drain();
    groupEvidence(fixture, recipe, current, 0, keys, prefix + "-release-ui");
    REQUIRE(values(fixture) == moved);
    ResponsiveUndoableAction* action {};
    if (moved != before) {
        action = &transformAction(fixture);
        action->handleUpdateNowIfNeeded();
        groupEvidence(fixture, recipe, current, 0, keys, prefix + "-release-action");
        fixture.watch.undo();
        REQUIRE(values(fixture) == before);
        groupEvidence(fixture, recipe, current, 0, keys, prefix + "-undo-sync");
        action->handleUpdateNowIfNeeded();
        groupEvidence(fixture, recipe, current, 0, keys, prefix + "-undo-action");
    }
    if (prior != nullptr) {
        REQUIRE(fixture.watch.getUndoManager().canUndo());
        REQUIRE(delay.commandValue(CycDelay::Feedback) == editedDelay);
        fixture.watch.undo();
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        prior->handleUpdateNowIfNeeded();
        REQUIRE(delay.commandValue(CycDelay::Feedback) == originalDelay);
        REQUIRE(values(fixture) == before);
        groupEvidence(fixture, recipe, current, 0, keys, prefix + "-undo-delay-action");
        fixture.watch.redo();
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        prior->handleUpdateNowIfNeeded();
        REQUIRE(delay.commandValue(CycDelay::Feedback) == editedDelay);
        REQUIRE(values(fixture) == before);
        groupEvidence(fixture, recipe, current, 0, keys, prefix + "-redo-delay-action");
    }
    if (action != nullptr) {
        fixture.watch.redo();
        REQUIRE(values(fixture) == moved);
        groupEvidence(fixture, recipe, current, 0, keys, prefix + "-redo-sync");
        action->handleUpdateNowIfNeeded();
        groupEvidence(fixture, recipe, current, 0, keys, prefix + "-redo-action");
    } else if (prior == nullptr) {
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
    }
    const auto counts = MeshOperationDiagnostics::counts();
    REQUIRE(counts.deepMeshCopies == recipe.baseline.deepMeshCopies);
    REQUIRE(counts.jsonWrites == recipe.baseline.jsonWrites);
    REQUIRE(counts.xmlWrites == recipe.baseline.xmlWrites);
    std::cout << "EnvelopeGroupCompletion " << prefix << " netChanged=" << (moved != before)
              << " originalDirty=" << fixture.watch.getHaveEdited() << '\n';
}

struct MembershipUntracked {
    using Type = bool EditWatcher::*;
    friend Type groupMember(MembershipUntracked);
};

template struct GroupPrivateRead<MembershipUntracked, &EditWatcher::editedWithoutUndo>;

void rememberMembership(Fixture& fixture) {
    for (const auto* vertex : fixture.mesh().getVerts()) {
        if (fixture.vertexIds.find(vertex) == fixture.vertexIds.end()) {
            fixture.vertexIds.emplace(vertex, int(fixture.vertexIds.size()));
        }
    }
    for (const auto* cube : fixture.mesh().getCubes()) {
        if (fixture.cubeIds.find(cube) == fixture.cubeIds.end()) {
            fixture.cubeIds.emplace(cube, int(fixture.cubeIds.size()));
        }
    }
}

std::vector<ResponsiveUndoableAction*> membershipActions(Fixture& fixture) {
    juce::Array<const juce::UndoableAction*> recorded;
    fixture.watch.getUndoManager().getActionsInCurrentTransaction(recorded);
    std::vector<ResponsiveUndoableAction*> result;
    for (const auto* item : recorded) {
        auto* action = dynamic_cast<ResponsiveUndoableAction*>(const_cast<juce::UndoableAction*>(item));
        REQUIRE(action != nullptr);
        result.push_back(action);
    }
    return result;
}

void membershipKey(Fixture& fixture, int code) {
    auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
    keyboard.setFocusedInteractor(&fixture.input, true);
    juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
    const juce::KeyPress key(code, juce::ModifierKeys(), code < 128 ? juce::juce_wchar(code) : 0);
    auto& manager = keyboard.getCommandManager();
    REQUIRE(manager.getKeyMappings()->findCommandForKeyPress(key) == KeyboardInputHandler::CommandEraseSelected);
    juce::ApplicationCommandTarget::InvocationInfo invocation(KeyboardInputHandler::CommandEraseSelected);
    invocation.invocationMethod = juce::ApplicationCommandTarget::InvocationInfo::fromKeyPress;
    invocation.originatingComponent = fixture.canvas;
    invocation.keyPress = key;
    invocation.isKeyDown = true;
    REQUIRE(manager.invoke(invocation, false));
}

struct MembershipRecipe {
    int operation {};
    juce::Point<int> pressed;
    int key {};
    std::vector<Vertex*> vertices;
    std::vector<VertCube*> cubes;
    std::vector<Values> values;
    MeshOperationDiagnostics::Counts baseline;
    DragNotifications& notifications;
    std::vector<ResponsiveUndoableAction*> actions;
};

void membershipEvidence(Fixture& fixture, const MembershipRecipe& recipe, juce::Point<int> pixel,
                        int buttons, const juce::String& name) {
    rememberMembership(fixture);
    evidence(fixture, name);
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    for (const int value : { recipe.operation, pixel.x, pixel.y, recipe.pressed.x, recipe.pressed.y,
                             buttons, recipe.key }) {
        bytes.writeInt(value);
    }
    for (const int key : { AppSettings::SelectWithRight, AppSettings::SnapMode, AppSettings::LinkYellow,
                           AppSettings::LinkRed, AppSettings::LinkBlue, AppSettings::CollisionDetection }) {
        bytes.writeInt(fixture.repo.get<Settings>("Settings").getGlobalSettingValue(key));
    }
    const auto box = (fixture.input.*InteractionAccess::box())();
    for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        bytes.writeFloat(box[dimension].getCurrentValue());
        bytes.writeFloat(box[dimension].getTargetValue());
        bytes.writeFloat(box.depthAt(dimension));
    }
    bytes.writeInt(int(recipe.vertices.size()));
    for (std::size_t index = 0; index < recipe.vertices.size(); ++index) {
        bytes.writeInt(fixture.vertexId(recipe.vertices[index]));
        for (const float value : recipe.values[index]) {
            bytes.writeFloat(value);
        }
    }
    bytes.writeInt(int(recipe.cubes.size()));
    for (const auto* cube : recipe.cubes) {
        bytes.writeInt(fixture.cubeId(cube));
    }
    auto& collider = fixture.input.getCollisionDetector();
    std::vector<int> selectedLines;
    for (const auto* cube : collider.*groupMember(GroupSelectedLines {})) {
        selectedLines.push_back(fixture.cubeId(cube));
    }
    std::sort(selectedLines.begin(), selectedLines.end());
    bytes.writeInt(int(selectedLines.size()));
    for (const int id : selectedLines) {
        bytes.writeInt(id);
    }
    bytes.writeInt(collider.*groupMember(GroupComparisonCount {}));
    bytes.writeInt(fixture.watch.*groupMember(MembershipUntracked {}));
    bytes.writeInt((fixture.input.*InteractionAccess::transform()).isPending());
    bytes.writeInt(int(recipe.actions.size()));
    for (auto* action : recipe.actions) {
        bytes.writeString(action->getDescription());
        bytes.writeInt(action->isUpdatePending());
    }
    bytes.writeInt(int(recipe.notifications.events.size()));
    for (const auto& event : recipe.notifications.events) {
        bytes.writeInt(event.focus);
        bytes.writeInt(event.current);
        bytes.writeInt(event.selected);
        bytes.writeInt(event.frames);
        for (const float value : event.values) {
            bytes.writeFloat(value);
        }
    }
    const auto counts = MeshOperationDiagnostics::counts();
    for (const auto value : { counts.vertexCopies - recipe.baseline.vertexCopies,
                              counts.ownerEntriesCopied - recipe.baseline.ownerEntriesCopied,
                              counts.deepMeshCopies - recipe.baseline.deepMeshCopies,
                              counts.jsonWrites - recipe.baseline.jsonWrites,
                              counts.xmlWrites - recipe.baseline.xmlWrites }) {
        bytes.writeInt64(juce::int64(value));
    }
    auto& updater = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
    for (auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(),
                         updater.getFFTProcessor(), updater.getFXProcessor() }) {
        const auto* detail = dynamic_cast<const DynamicDetailUpdateable*>(stage);
        REQUIRE(detail != nullptr);
        bytes.writeInt(detail->isDetailReduced());
    }
    const auto original = evidenceDirectory(name, true);
    for (const auto& path : { original, evidenceDirectory(name, false) }) {
        if (path.isEmpty()) {
            continue;
        }
        const auto file = juce::File(path).getChildFile(name + ".membership.bin");
        if (path == original && file.existsAsFile()) {
            juce::MemoryBlock previous;
            REQUIRE(file.loadFileAsData(previous));
            REQUIRE(previous.getSize() == bytes.getDataSize());
            REQUIRE(std::memcmp(previous.getData(), bytes.getData(), previous.getSize()) == 0);
        } else {
            REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
        }
    }
    std::cout << "EnvelopeMembershipRecipe " << name << " operation=" << recipe.operation
              << " pixel=" << pixel.x << ',' << pixel.y << " buttons=" << buttons
              << " verts=" << fixture.mesh().getNumVerts() << " cubes=" << fixture.mesh().getNumCubes()
              << " loopMembers=" << fixture.mesh().loopCubes.size()
              << " sustainMembers=" << fixture.mesh().sustainCubes.size()
              << " actions=" << recipe.actions.size()
              << " pendingTransform=" << (fixture.input.*InteractionAccess::transform()).isPending()
              << " untracked=" << (fixture.watch.*groupMember(MembershipUntracked {})) << '\n';
}

void membershipRoles(Fixture& fixture, const MembershipRecipe& recipe, juce::Point<int> pixel,
                     const juce::String& prefix, bool reverse = false) {
    fixture.drain();
    membershipEvidence(fixture, recipe, pixel, 0, prefix + "-ui");
    for (std::size_t index = 0; index < recipe.actions.size(); ++index) {
        const auto role = reverse ? recipe.actions.size() - index - 1 : index;
        recipe.actions[role]->handleUpdateNowIfNeeded();
        membershipEvidence(fixture, recipe, pixel, 0, prefix + "-role" + juce::String(int(role)));
    }
}

void requireNoMembershipCopies(const MembershipRecipe& recipe) {
    const auto counts = MeshOperationDiagnostics::counts();
    REQUIRE(counts.deepMeshCopies == recipe.baseline.deepMeshCopies);
    REQUIRE(counts.jsonWrites == recipe.baseline.jsonWrites);
    REQUIRE(counts.xmlWrites == recipe.baseline.xmlWrites);
}

void membershipCreation(Fixture& fixture, bool reject, const juce::String& prefix, bool priorDelay) {
    auto& delay = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay().parameters();
    const double originalDelay = delay.commandValue(CycDelay::Feedback);
    auto* prior = priorDelay ? &priorDelayAction(fixture) : nullptr;
    const double editedDelay = delay.commandValue(CycDelay::Feedback);
    const auto start = reject ? fixture.pixel(0.47f, 0.65f) : fixture.pixel(1.2f, 0.35f);
    const bool alternate = fixture.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::SelectWithRight) != 0;
    const int button = alternate ? juce::ModifierKeys::leftButtonModifier : juce::ModifierKeys::rightButtonModifier;
    DragNotifications notifications(fixture, true);
    MembershipRecipe recipe { reject ? 1 : 0, start, 0, fixture.mesh().getVerts(), fixture.mesh().getCubes(),
                              values(fixture), MeshOperationDiagnostics::counts(), notifications, {} };
    fixture.input.mouseMove(groupEvent(fixture, start, start, 0));
    membershipEvidence(fixture, recipe, start, 0, prefix + "-before");
    fixture.input.mouseDown(groupEvent(fixture, start, start, button));
    REQUIRE(fixture.input.state.actionState == PanelState::CreatingVertex);
    if (reject) {
        REQUIRE(fixture.mesh().getVerts() == recipe.vertices);
        REQUIRE(fixture.mesh().getCubes() == recipe.cubes);
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
    } else {
        REQUIRE(fixture.mesh().getNumVerts() == int(recipe.vertices.size()) + VertCube::numVerts);
        REQUIRE(fixture.mesh().getNumCubes() == int(recipe.cubes.size()) + 1);
        recipe.actions = membershipActions(fixture);
        REQUIRE(recipe.actions.size() == 2);
    }
    membershipEvidence(fixture, recipe, start, button, prefix + "-down-sync");
    membershipRoles(fixture, recipe, start, prefix + "-down");
    const auto inserted = values(fixture);
    const auto insertedVertices = fixture.mesh().getVerts();
    const auto insertedCubes = fixture.mesh().getCubes();
    const int horizontalStep = reject ? 0 : 7;
    for (int move = 1; move <= 2; ++move) {
        const auto current = start.translated(horizontalStep * move, -5 * move);
        fixture.input.mouseDrag(groupEvent(fixture, current, start, button));
        REQUIRE(fixture.input.state.actionState == PanelState::DraggingVertex);
        const auto phase = prefix + "-move" + juce::String(move);
        membershipEvidence(fixture, recipe, current, button, phase + "-sync");
        fixture.drain();
        membershipEvidence(fixture, recipe, current, button, phase + "-ui");
    }
    const auto moved = values(fixture);
    REQUIRE(moved != inserted);
    const auto current = start.translated(2 * horizontalStep, -10);
    fixture.input.mouseUp(groupEvent(fixture, current, start, 0));
    auto transformed = recipe;
    transformed.actions = membershipActions(fixture);
    REQUIRE(transformed.actions.size() == 1);
    REQUIRE(dynamic_cast<TransformVerticesAction*>(transformed.actions.front()) != nullptr);
    membershipEvidence(fixture, transformed, current, 0, prefix + "-release-sync");
    membershipRoles(fixture, transformed, current, prefix + "-release");
    REQUIRE(values(fixture) == moved);
    fixture.watch.undo();
    REQUIRE(values(fixture) == inserted);
    membershipEvidence(fixture, transformed, current, 0, prefix + "-undo-transform-sync");
    membershipRoles(fixture, transformed, current, prefix + "-undo-transform");
    if (!reject) {
        fixture.watch.undo();
        REQUIRE(fixture.mesh().getVerts() == recipe.vertices);
        REQUIRE(fixture.mesh().getCubes() == recipe.cubes);
        REQUIRE(values(fixture) == recipe.values);
        membershipEvidence(fixture, recipe, current, 0, prefix + "-undo-create-sync");
        membershipRoles(fixture, recipe, current, prefix + "-undo-create", true);
    }
    if (prior != nullptr) {
        REQUIRE(delay.commandValue(CycDelay::Feedback) == editedDelay);
        fixture.watch.undo();
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        prior->handleUpdateNowIfNeeded();
        REQUIRE(delay.commandValue(CycDelay::Feedback) == originalDelay);
        membershipEvidence(fixture, recipe, current, 0, prefix + "-undo-delay");
        fixture.watch.redo();
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        prior->handleUpdateNowIfNeeded();
        REQUIRE(delay.commandValue(CycDelay::Feedback) == editedDelay);
        membershipEvidence(fixture, recipe, current, 0, prefix + "-redo-delay");
    }
    if (!reject) {
        fixture.watch.redo();
        REQUIRE(fixture.mesh().getVerts() == insertedVertices);
        REQUIRE(fixture.mesh().getCubes() == insertedCubes);
        REQUIRE(values(fixture) == inserted);
        membershipEvidence(fixture, recipe, current, 0, prefix + "-redo-create-sync");
        membershipRoles(fixture, recipe, current, prefix + "-redo-create");
    }
    fixture.watch.redo();
    REQUIRE(values(fixture) == moved);
    membershipEvidence(fixture, transformed, current, 0, prefix + "-redo-transform-sync");
    membershipRoles(fixture, transformed, current, prefix + "-redo-transform");
    requireNoMembershipCopies(recipe);
}

void membershipEmptyRecovery() {
    Fixture fixture(LayerGroups::GroupVolume, false, "SimpleBass.cyc");
    const auto start = fixture.pixel(0.f, 1.f);
    const auto expanded = fixture.pixel(1.39f, 0.f).translated(0, 1);
    const int right = juce::ModifierKeys::rightButtonModifier;
    const int shift = juce::ModifierKeys::shiftModifier;
    fixture.input.mouseMove(groupEvent(fixture, start, start, 0, shift));
    fixture.input.mouseDown(groupEvent(fixture, start, start, right, shift));
    REQUIRE(fixture.input.state.actionState == PanelState::BoxSelecting);
    fixture.input.mouseDrag(groupEvent(fixture, expanded, start, right, shift));
    fixture.input.mouseUp(groupEvent(fixture, expanded, start, 0, shift));
    fixture.drain();
    REQUIRE_FALSE(fixture.input.getSelected().empty());
    fixture.watch.reset();
    DragNotifications notifications(fixture, true);
    MembershipRecipe removed { 2, start, juce::KeyPress::deleteKey,
                               fixture.mesh().getVerts(), fixture.mesh().getCubes(), values(fixture),
                               MeshOperationDiagnostics::counts(), notifications, {} };
    membershipEvidence(fixture, removed, expanded, 0, "membership-empty-selected");
    membershipKey(fixture, juce::KeyPress::deleteKey);
    REQUIRE(fixture.mesh().getNumCubes() == 0);
    REQUIRE(fixture.mesh().getNumVerts() == 0);
    removed.actions = membershipActions(fixture);
    REQUIRE(removed.actions.size() == 2);
    membershipEvidence(fixture, removed, expanded, 0, "membership-empty-delete-sync");
    membershipRoles(fixture, removed, expanded, "membership-empty-delete");
    // The source's normal queued preparation must leave this actual mesh empty;
    // bootstrap defaults are not an interactive delete-all recovery operation.
    REQUIRE(fixture.mesh().getNumCubes() == 0);
    REQUIRE(fixture.mesh().getNumVerts() == 0);
    REQUIRE(fixture.mesh().loopCubes.empty());
    REQUIRE(fixture.mesh().sustainCubes.empty());

    const auto create = [&](float phase, float amplitude, const juce::String& prefix) {
        const auto pixel = fixture.pixel(phase, amplitude);
        MembershipRecipe recipe { 0, pixel, 0, fixture.mesh().getVerts(), fixture.mesh().getCubes(),
                                  values(fixture), MeshOperationDiagnostics::counts(), notifications, {} };
        fixture.input.mouseMove(groupEvent(fixture, pixel, pixel, 0));
        membershipEvidence(fixture, recipe, pixel, 0, prefix + "-before");
        fixture.input.mouseDown(groupEvent(fixture, pixel, pixel, right));
        REQUIRE(fixture.input.state.actionState == PanelState::CreatingVertex);
        REQUIRE(fixture.mesh().getNumCubes() == int(recipe.cubes.size()) + 1);
        REQUIRE(fixture.mesh().getNumVerts() == int(recipe.vertices.size()) + VertCube::numVerts);
        recipe.actions = membershipActions(fixture);
        REQUIRE(recipe.actions.size() == 2);
        membershipEvidence(fixture, recipe, pixel, right, prefix + "-down-sync");
        membershipRoles(fixture, recipe, pixel, prefix + "-down");
        fixture.input.mouseUp(groupEvent(fixture, pixel, pixel, 0));
        membershipEvidence(fixture, recipe, pixel, 0, prefix + "-release-sync");
        membershipRoles(fixture, recipe, pixel, prefix + "-release");
        REQUIRE(fixture.mesh().getNumCubes() == int(recipe.cubes.size()) + 1);
        REQUIRE(fixture.mesh().getNumVerts() == int(recipe.vertices.size()) + VertCube::numVerts);
        const auto snapshot = fixture.input.rasterizerSnapshot();
        std::cout << "EnvelopeMembershipEmptyStatus " << prefix
                  << " sampleable=" << snapshot.isSampleable()
                  << " intercepts=" << snapshot.intercepts().size()
                  << " cubes=" << fixture.mesh().getNumCubes() << '\n';
        return recipe;
    };
    const auto first = create(0.2f, 0.3f, "membership-empty-first");
    REQUIRE(fixture.mesh().getNumCubes() == 1);
    const auto firstValues = values(fixture);
    const auto firstVertices = fixture.mesh().getVerts();
    const auto firstCubes = fixture.mesh().getCubes();
    const auto second = create(0.7f, 0.6f, "membership-empty-second");
    REQUIRE(fixture.mesh().getNumCubes() == 2);
    const auto secondValues = values(fixture);
    const auto secondVertices = fixture.mesh().getVerts();
    const auto secondCubes = fixture.mesh().getCubes();
    fixture.watch.undo();
    REQUIRE(fixture.mesh().getVerts() == firstVertices);
    REQUIRE(fixture.mesh().getCubes() == firstCubes);
    REQUIRE(values(fixture) == firstValues);
    membershipEvidence(fixture, second, second.pressed, 0, "membership-empty-undo-second-sync");
    membershipRoles(fixture, second, second.pressed, "membership-empty-undo-second", true);
    fixture.watch.undo();
    REQUIRE(fixture.mesh().getNumCubes() == 0);
    REQUIRE(fixture.mesh().getNumVerts() == 0);
    membershipEvidence(fixture, first, first.pressed, 0, "membership-empty-undo-first-sync");
    membershipRoles(fixture, first, first.pressed, "membership-empty-undo-first", true);
    REQUIRE(fixture.mesh().getNumCubes() == 0);
    REQUIRE(fixture.mesh().getNumVerts() == 0);
    fixture.watch.redo();
    REQUIRE(fixture.mesh().getVerts() == firstVertices);
    REQUIRE(fixture.mesh().getCubes() == firstCubes);
    REQUIRE(values(fixture) == firstValues);
    membershipEvidence(fixture, first, first.pressed, 0, "membership-empty-redo-first-sync");
    membershipRoles(fixture, first, first.pressed, "membership-empty-redo-first");
    fixture.watch.redo();
    REQUIRE(fixture.mesh().getVerts() == secondVertices);
    REQUIRE(fixture.mesh().getCubes() == secondCubes);
    REQUIRE(values(fixture) == secondValues);
    membershipEvidence(fixture, second, second.pressed, 0, "membership-empty-redo-second-sync");
    membershipRoles(fixture, second, second.pressed, "membership-empty-redo-second");
    requireNoMembershipCopies(removed);
}

struct PencilModeller {
    using Type = std::unique_ptr<AutoModeller> Interactor2D::*;
    friend Type groupMember(PencilModeller);
};

struct PencilFitted {
    using Type = std::vector<Intercept> AutoModeller::*;
    friend Type groupMember(PencilFitted);
};

struct PencilRandom {
    using Type = juce::Random AutoModeller::*;
    friend Type groupMember(PencilRandom);
};

template struct GroupPrivateRead<PencilModeller, &Interactor2D::pencilModeller>;
template struct GroupPrivateRead<PencilFitted, &AutoModeller::points>;
template struct GroupPrivateRead<PencilRandom, &AutoModeller::random>;

enum class PencilPhase { Before, Down, Move, Release, Ui, Role, Undo, Redo, Tool };

struct PencilProbe final : InteractorListener {
    PencilProbe(Fixture& fixture, bool creating) :
            fixture        (fixture)
        ,   creating       (creating)
        ,   preparedBefore (fixture.input.rasterizerSnapshot())
        ,   vertices       (fixture.mesh().getVerts())
        ,   cubes          (fixture.mesh().getCubes())
        ,   original       (values(fixture))
        ,   baseline       (MeshOperationDiagnostics::counts())
        ,   notifications  (fixture, true) {
        fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::Tool) = Tools::Pencil;
        fixture.input.*groupMember(PencilModeller {}) = std::make_unique<AutoModeller>(713);
        fixture.input.addListener(this);
    }

    ~PencilProbe() override { fixture.input.removeListener(this); }

    AutoModeller& fitter() { return *(fixture.input.*groupMember(PencilModeller {})); }
    const std::vector<Intercept>& fitted() { return fitter().*groupMember(PencilFitted {}); }
    juce::int64 seed() { return (fitter().*groupMember(PencilRandom {})).getSeed(); }
    bool pending() { return (fixture.input.*InteractionAccess::transform()).isPending(); }

    void cubesRemoved(const std::vector<VertCube*>& changed) override {
        ++removalCalls;
        removed = changed;
        const auto snapshot = fixture.input.rasterizerSnapshot();
        samePreparedAtRemoval = &snapshot.intercepts() == &preparedBefore.intercepts();
        liveAtRemoval = std::all_of(changed.begin(), changed.end(), [&](auto* cube) {
            const auto& live = fixture.mesh().getCubes();
            return std::find(live.begin(), live.end(), cube) != live.end();
        });
    }

    Fixture& fixture;
    bool creating;
    Rasterization::SnapshotView preparedBefore;
    std::vector<Vertex*> vertices;
    std::vector<VertCube*> cubes;
    std::vector<Values> original;
    MeshOperationDiagnostics::Counts baseline;
    DragNotifications notifications;
    std::vector<VertCube*> removed;
    int removalCalls {};
    bool samePreparedAtRemoval {};
    bool liveAtRemoval {};
};

void pencilIntercepts(Fixture& fixture, juce::MemoryOutputStream& bytes,
                      const std::vector<Intercept>& intercepts) {
    bytes.writeInt(int(intercepts.size()));
    for (const auto& point : intercepts) {
        bytes.writeFloat(point.x);
        bytes.writeFloat(point.y);
        bytes.writeFloat(point.shp);
        bytes.writeInt(fixture.cubeId(point.cube));
    }
}

void pencilEvidence(PencilProbe& probe, juce::Point<int> pixel, juce::Point<int> start,
                    int buttons, PencilPhase phase, const juce::String& name) {
    auto& fixture = probe.fixture;
    rememberMembership(fixture);
    evidence(fixture, name);
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    for (const int value : { int(probe.creating), int(phase), pixel.x, pixel.y, start.x, start.y, buttons,
                             int(fixture.input.state.actionState), int(probe.pending()) }) {
        bytes.writeInt(value);
    }
    for (const int key : { AppSettings::Tool, AppSettings::SelectWithRight, AppSettings::LinkYellow,
                           AppSettings::LinkRed, AppSettings::LinkBlue }) {
        bytes.writeInt(fixture.repo.get<Settings>("Settings").getGlobalSettingValue(key));
    }
    bytes.writeFloat(fixture.input.state.realValues[PanelState::PencilSmooth]);
    bytes.writeFloat(fixture.input.state.lastMouse.x);
    bytes.writeFloat(fixture.input.state.lastMouse.y);
    bytes.writeInt(int(fixture.input.pencilPath.size()));
    for (const auto& point : fixture.input.pencilPath) {
        bytes.writeFloat(point.x);
        bytes.writeFloat(point.y);
    }
    bytes.writeInt64(probe.seed());
    pencilIntercepts(fixture, bytes, probe.fitted());
    pencilIntercepts(fixture, bytes, probe.preparedBefore.intercepts());
    for (const int value : { probe.removalCalls, int(probe.liveAtRemoval), int(probe.samePreparedAtRemoval),
                             int(probe.removed.size()) }) {
        bytes.writeInt(value);
    }
    for (const auto* cube : probe.removed) {
        bytes.writeInt(fixture.cubeId(cube));
    }
    const auto actions = membershipActions(fixture);
    bytes.writeInt(int(actions.size()));
    for (auto* action : actions) {
        bytes.writeString(action->getDescription());
        bytes.writeInt(action->isUpdatePending());
    }
    bytes.writeInt(fixture.watch.*groupMember(MembershipUntracked {}));
    bytes.writeInt(int(probe.notifications.events.size()));
    for (const auto& event : probe.notifications.events) {
        bytes.writeInt(event.focus);
        bytes.writeInt(event.current);
        bytes.writeInt(event.selected);
        bytes.writeInt(event.frames);
        for (const float value : event.values) {
            bytes.writeFloat(value);
        }
    }
    const auto counts = MeshOperationDiagnostics::counts();
    for (const auto value : { counts.vertexCopies - probe.baseline.vertexCopies,
                              counts.ownerEntriesCopied - probe.baseline.ownerEntriesCopied,
                              counts.deepMeshCopies - probe.baseline.deepMeshCopies,
                              counts.jsonWrites - probe.baseline.jsonWrites,
                              counts.xmlWrites - probe.baseline.xmlWrites }) {
        bytes.writeInt64(juce::int64(value));
    }
    bytes.writeInt(-1);
    auto& updater = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
    for (auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(),
                         updater.getFFTProcessor(), updater.getFXProcessor() }) {
        const auto* detail = dynamic_cast<const DynamicDetailUpdateable*>(stage);
        REQUIRE(detail != nullptr);
        bytes.writeInt(detail->isDetailReduced());
    }
    const auto original = evidenceDirectory(name, true);
    for (const auto& path : { original, evidenceDirectory(name, false) }) {
        if (path.isEmpty()) {
            continue;
        }
        const auto file = juce::File(path).getChildFile(name + ".pencil.bin");
        if (path == original && file.existsAsFile()) {
            juce::MemoryBlock previous;
            REQUIRE(file.loadFileAsData(previous));
            REQUIRE(previous.getSize() == bytes.getDataSize());
            REQUIRE(std::memcmp(previous.getData(), bytes.getData(), previous.getSize()) == 0);
        } else {
            REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
        }
    }
    std::cout << "EnvelopePencilTrace " << name << " create=" << probe.creating
              << " action=" << fixture.input.state.actionState << " path=" << fixture.input.pencilPath.size()
              << " fitted=" << probe.fitted().size() << " seed=" << probe.seed()
              << " pending=" << probe.pending() << " removed=" << probe.removed.size()
              << " actions=" << actions.size() << " rawDetail=not-exposed" << '\n';
}

void pencilRoles(PencilProbe& probe, juce::Point<int> pixel, juce::Point<int> start,
                 const std::vector<ResponsiveUndoableAction*>& actions, const juce::String& prefix,
                 bool reverse = false) {
    probe.fixture.drain();
    pencilEvidence(probe, pixel, start, 0, PencilPhase::Ui, prefix + "-ui");
    for (std::size_t index = 0; index < actions.size(); ++index) {
        const auto role = reverse ? actions.size() - index - 1 : index;
        actions[role]->handleUpdateNowIfNeeded();
        pencilEvidence(probe, pixel, start, 0, PencilPhase::Role, prefix + "-role" + juce::String(int(role)));
    }
}

void pencilToolToSelector(Fixture& fixture) {
    auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
    keyboard.setFocusedInteractor(&fixture.input, true);
    const juce::KeyPress key('4', juce::ModifierKeys(), '4');
    auto& manager = keyboard.getCommandManager();
    REQUIRE(manager.getKeyMappings()->findCommandForKeyPress(key) == KeyboardInputHandler::CommandSelectTool);
    juce::ApplicationCommandTarget::InvocationInfo invocation(KeyboardInputHandler::CommandSelectTool);
    invocation.invocationMethod = juce::ApplicationCommandTarget::InvocationInfo::fromKeyPress;
    invocation.originatingComponent = fixture.canvas;
    invocation.keyPress = key;
    invocation.isKeyDown = true;
    REQUIRE(manager.invoke(invocation, false));
}

struct PencilMarkers {
    Vertex* loop {};
    Vertex* sustain {};
};

PencilMarkers selectPencilLoop(Fixture& fixture) {
    const auto hits = fixture.hits();
    const auto find = [&](int id) {
        const auto found = std::find_if(hits.begin(), hits.end(), [&](const auto& hit) {
            return fixture.vertexId(hit.vertex) == id;
        });
        REQUIRE(found != hits.end());
        return *found;
    };
    const auto loop = find(0);
    const auto sustain = find(8);
    fixture.click(loop);
    if (fixture.mesh().loopCubes.count(loop.vertex->owners[0]) == 0) {
        fixture.input.triggerButton(CycleTour::IdBttnLoop);
        fixture.drain();
    }
    fixture.input.deselectAll();
    fixture.click(sustain);
    if (fixture.mesh().sustainCubes.count(sustain.vertex->owners[0]) == 0) {
        fixture.input.triggerButton(CycleTour::IdBttnSustain);
        fixture.drain();
    }
    fixture.input.deselectAll();
    fixture.click(loop);
    fixture.drain();
    REQUIRE(fixture.mesh().loopCubes.count(loop.vertex->owners[0]) == 1);
    REQUIRE(fixture.mesh().sustainCubes.count(sustain.vertex->owners[0]) == 1);
    fixture.watch.reset();
    return { loop.vertex, sustain.vertex };
}

void pencilStroke(Fixture& fixture, bool creating, juce::Point<int> start,
                  const std::array<juce::Point<int>, 2>& moves, const juce::String& prefix,
                  bool priorDelay = false, bool switchTool = false, PencilMarkers markers = {}) {
    auto& delay = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay().parameters();
    const double originalDelay = delay.commandValue(CycDelay::Feedback);
    auto* prior = priorDelay ? &priorDelayAction(fixture) : nullptr;
    const double editedDelay = delay.commandValue(CycDelay::Feedback);
    PencilProbe probe(fixture, creating);
    const auto loops = fixture.mesh().loopCubes;
    const auto sustains = fixture.mesh().sustainCubes;
    std::array<std::array<std::uint64_t, 3>, 5> sourceWork;
    for (std::size_t index = 0; index < sourceWork.size(); ++index) {
        sourceWork[index] = { fixture.work[index].updates, fixture.work[index].reductions, fixture.work[index].restores };
    }
    const int button = creating ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier;
    fixture.input.mouseMove(groupEvent(fixture, start, start, 0));
    pencilEvidence(probe, start, start, 0, PencilPhase::Before, prefix + "-before");
    fixture.input.mouseDown(groupEvent(fixture, start, start, button));
    REQUIRE(fixture.input.state.actionState == (creating ? PanelState::PaintingCreate : PanelState::PaintingEdit));
    REQUIRE(probe.pending() == !creating);
    pencilEvidence(probe, start, start, button, PencilPhase::Down, prefix + "-down-sync");
    fixture.drain();
    pencilEvidence(probe, start, start, 0, PencilPhase::Ui, prefix + "-down-ui");
    int move {};
    for (const auto pixel : moves) {
        fixture.input.mouseDrag(groupEvent(fixture, pixel, start, button));
        REQUIRE(fixture.mesh().getVerts() == probe.vertices);
        REQUIRE(fixture.mesh().getCubes() == probe.cubes);
        REQUIRE(fixture.mesh().loopCubes == loops);
        REQUIRE(fixture.mesh().sustainCubes == sustains);
        if (creating) {
            REQUIRE(values(fixture) == probe.original);
            REQUIRE(probe.fitted().empty());
            REQUIRE(probe.seed() == 713);
            for (std::size_t index = 0; index < sourceWork.size(); ++index) {
                REQUIRE(fixture.work[index].updates == sourceWork[index][0]);
                REQUIRE(fixture.work[index].reductions == sourceWork[index][1]);
                REQUIRE(fixture.work[index].restores == sourceWork[index][2]);
            }
        } else {
            const auto current = values(fixture);
            for (std::size_t index = 0; index < current.size(); ++index) {
                for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                    if (dimension != Vertex::Amp) {
                        REQUIRE(current[index][dimension] == probe.original[index][dimension]);
                    }
                }
            }
            if (markers.loop != nullptr && move == 0) {
                REQUIRE(markers.loop->values[Vertex::Amp] != markers.sustain->values[Vertex::Amp]);
            }
        }
        const auto phase = prefix + "-move" + juce::String(++move);
        pencilEvidence(probe, pixel, start, button, PencilPhase::Move, phase + "-sync");
        fixture.drain();
        pencilEvidence(probe, pixel, start, 0, PencilPhase::Ui, phase + "-ui");
    }
    const auto held = values(fixture);
    if (switchTool) {
        pencilToolToSelector(fixture);
        pencilEvidence(probe, moves.back(), start, 0, PencilPhase::Tool, prefix + "-tool-sync");
        fixture.drain();
        pencilEvidence(probe, moves.back(), start, 0, PencilPhase::Ui, prefix + "-tool-ui");
    }
    const auto pointer = fixture.input.state.currentMouse;
    const auto release = moves.back().translated(23, 17);
    fixture.input.mouseUp(groupEvent(fixture, release, start, 0));
    REQUIRE(fixture.input.state.currentMouse.x == pointer.x);
    REQUIRE(fixture.input.state.currentMouse.y == pointer.y);
    REQUIRE_FALSE(probe.pending());
    const auto actions = membershipActions(fixture);
    if (switchTool && creating) {
        REQUIRE(probe.fitted().empty());
        REQUIRE(values(fixture) == probe.original);
        REQUIRE(fixture.mesh().getVerts() == probe.vertices);
        REQUIRE(fixture.mesh().getCubes() == probe.cubes);
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
    } else {
        REQUIRE(actions.size() == std::size_t(creating ? 2 : 1));
        REQUIRE(fixture.input.pencilPath.empty() == !switchTool);
        if (creating) {
            REQUIRE(probe.fitted().size() >= 2);
            REQUIRE(probe.removalCalls == 1);
            REQUIRE(probe.samePreparedAtRemoval);
            REQUIRE(probe.liveAtRemoval);
            std::vector<VertCube*> appended;
            for (auto* cube : fixture.mesh().getCubes()) {
                if (std::find(probe.cubes.begin(), probe.cubes.end(), cube) == probe.cubes.end()) {
                    appended.push_back(cube);
                }
            }
            REQUIRE(appended.size() == probe.fitted().size());
            for (std::size_t index = 0; index < appended.size(); ++index) {
                const auto low = appended[index]->getFace(Vertex::Time, VertCube::LowPole);
                const auto high = appended[index]->getFace(Vertex::Time, VertCube::HighPole);
                for (int corner = 0; corner < VertCube::numVerts / 2; ++corner) {
                    REQUIRE(low[corner]->values[Vertex::Time] == 0.f);
                    REQUIRE(high[corner]->values[Vertex::Time] == 1.f);
                }
                for (const auto* vertex : appended[index]->lineVerts) {
                    REQUIRE(vertex->values[Vertex::Curve] == probe.fitted()[index].shp);
                }
            }
        } else {
            REQUIRE(values(fixture) != probe.original);
            if (switchTool) {
                REQUIRE(values(fixture) == held);
            }
        }
    }
    pencilEvidence(probe, release, start, 0, PencilPhase::Release, prefix + "-release-sync");
    pencilRoles(probe, release, start, actions, prefix + "-release");
    if (!(switchTool && creating)) {
        const auto future = values(fixture);
        const auto futureVertices = fixture.mesh().getVerts();
        const auto futureCubes = fixture.mesh().getCubes();
        fixture.watch.undo();
        pencilEvidence(probe, release, start, 0, PencilPhase::Undo, prefix + "-undo-sync");
        pencilRoles(probe, release, start, actions, prefix + "-undo", true);
        REQUIRE(fixture.mesh().getVerts() == probe.vertices);
        REQUIRE(fixture.mesh().getCubes() == probe.cubes);
        REQUIRE(values(fixture) == probe.original);
        if (prior != nullptr) {
            REQUIRE(delay.commandValue(CycDelay::Feedback) == editedDelay);
            fixture.watch.undo();
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            prior->handleUpdateNowIfNeeded();
            REQUIRE(delay.commandValue(CycDelay::Feedback) == originalDelay);
            pencilEvidence(probe, release, start, 0, PencilPhase::Undo, prefix + "-undo-delay");
            fixture.watch.redo();
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            prior->handleUpdateNowIfNeeded();
            REQUIRE(delay.commandValue(CycDelay::Feedback) == editedDelay);
            pencilEvidence(probe, release, start, 0, PencilPhase::Redo, prefix + "-redo-delay");
        }
        fixture.watch.redo();
        pencilEvidence(probe, release, start, 0, PencilPhase::Redo, prefix + "-redo-sync");
        pencilRoles(probe, release, start, actions, prefix + "-redo");
        REQUIRE(fixture.mesh().getVerts() == futureVertices);
        REQUIRE(fixture.mesh().getCubes() == futureCubes);
        REQUIRE(values(fixture) == future);
    }
    const auto counts = MeshOperationDiagnostics::counts();
    REQUIRE(counts.deepMeshCopies == probe.baseline.deepMeshCopies);
    REQUIRE(counts.jsonWrites == probe.baseline.jsonWrites);
    REQUIRE(counts.xmlWrites == probe.baseline.xmlWrites);
}

}

TEST_CASE("Original Envelope cached and Shift selection retains authored geometry and marker controls",
          "[cycle][envelope-point-selection][original-envelope-selection]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool realtime : { false, true }) {
        for (const int group : { LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch }) {
            CAPTURE(realtime, group);
            Fixture fixture(group, realtime);
            const auto prefix = juce::String("selection-g") + juce::String(group) + "-rt" + juce::String(int(realtime));
            const auto before = values(fixture);
            evidence(fixture, prefix + "-before");
            const auto hits = fixture.hits();
            REQUIRE(hits.size() >= 2);
            const auto first = hits.front();
            const auto second = hits.back();
            const auto fills = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
            fixture.input.mouseMove(fixture.event(first.pixel, false));
            REQUIRE(fixture.input.state.currentVertex == first.vertex);
            evidence(fixture, prefix + "-hover");
            fixture.input.mouseDown(fixture.event(second.pixel, true));
            REQUIRE(fixture.input.state.actionState == PanelState::ClickSelecting);
            REQUIRE(fixture.input.getSelected() == std::vector<Vertex*> { first.vertex });
            REQUIRE(fixture.input.state.currentVertex == second.vertex);
            evidence(fixture, prefix + "-cached-down");
            fixture.input.mouseUp(fixture.event(second.pixel, false));
            evidence(fixture, prefix + "-release-sync");
            fixture.drain();
            evidence(fixture, prefix + "-release-ui");
            fixture.click(second, juce::ModifierKeys::shiftModifier);
            REQUIRE(fixture.input.getSelected() == std::vector<Vertex*> { first.vertex, second.vertex });
            evidence(fixture, prefix + "-shift-add");
            fixture.click(first, juce::ModifierKeys::shiftModifier);
            REQUIRE(fixture.input.getSelected() == std::vector<Vertex*> { second.vertex });
            fixture.drain();
            evidence(fixture, prefix + "-shift-remove");
            REQUIRE(values(fixture) == before);
            REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
            REQUIRE_FALSE(fixture.watch.getHaveEdited());
            REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == fills);
        }
    }
}

TEST_CASE("Original Envelope Loop and Sustain commands use selected first owners and synchronize from Loop",
          "[cycle][envelope-markers][original-envelope-selection]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool realtime : { false, true }) {
        Fixture fixture(LayerGroups::GroupVolume, realtime);
        // At Cello's restored Red, the nearest shared corner's first owner is
        // outside this slice. Use a real morph command to reach the other end
        // of those same authored cubes for the accepted marker workflow.
        REQUIRE(fixture.repo.get<CycleMorphDocument>("CycleMorphDocument").setValue(Vertex::Red, 0.9));
        auto& surface = fixture.repo.get<Waveform3D>("Waveform3D");
        REQUIRE(GraphicProductsSource(fixture.repo).prepare(surface.getWindowWidthPixels()).status
                == GraphicProductsSource::Status::Ready);
        REQUIRE(fixture.input.getGraphicSource().prepareCrossSection(
                fixture.repo.getMorphPosition().getMorphPosition(), { 2.5f, 4 }).status
                == EnvelopeGraphicSource::Status::Ready);
        fixture.input.performUpdate(Update);
        fixture.drain();
        fixture.watch.reset();
        const auto prefix = juce::String("markers-valid-first-owner-rt") + juce::String(int(realtime));
        const auto untouched = values(fixture);
        evidence(fixture, prefix + "-before");
        fixture.input.triggerButton(CycleTour::IdBttnLoop);
        REQUIRE(values(fixture) == untouched);
        REQUIRE_FALSE(fixture.watch.getHaveEdited());
        evidence(fixture, prefix + "-empty");
        auto hits = fixture.hits();
        const auto snapshot = fixture.input.rasterizerSnapshot();
        std::vector<VertCube*> otherSliceSustains;
        for (auto* cube : fixture.mesh().sustainCubes) {
            if (std::none_of(snapshot.intercepts().begin(), snapshot.intercepts().end(), [cube](const auto& intercept) {
                    return intercept.cube == cube;
                })) {
                otherSliceSustains.push_back(cube);
            }
        }
        REQUIRE_FALSE(otherSliceSustains.empty());
        for (auto& hit : hits) {
            hit.intercept = -1;
            if (hit.vertex->getNumOwners() == 0) {
                continue;
            }
            for (std::size_t index = 0; index < snapshot.intercepts().size(); ++index) {
                if (snapshot.intercepts()[index].cube == hit.vertex->owners[0]) {
                    hit.intercept = int(index);
                }
            }
        }
        hits.erase(std::remove_if(hits.begin(), hits.end(), [&](const auto& hit) {
            return hit.intercept < 0 || hit.intercept >= int(snapshot.intercepts().size()) - 1;
        }), hits.end());
        std::sort(hits.begin(), hits.end(), [](const auto& first, const auto& second) {
            return first.intercept < second.intercept;
        });
        REQUIRE(hits.size() >= 3);
        const auto first = hits.front();
        const auto secondFound = std::find_if(hits.begin(), hits.end(), [&](const auto& hit) {
            return hit.intercept >= first.intercept + EnvRasterizer::loopMinSizeIcpts;
        });
        REQUIRE(secondFound != hits.end());
        const auto second = *secondFound;
        int initialLoop, initialSustain;
        fixture.input.getEnvRasterizer()->getIndices(initialLoop, initialSustain);
        REQUIRE(first.intercept <= initialSustain - EnvRasterizer::loopMinSizeIcpts);
        REQUIRE(first.vertex->getNumOwners() > 0);
        REQUIRE(second.vertex->getNumOwners() > 0);
        REQUIRE(first.vertex->owners[0] != second.vertex->owners[0]);
        fixture.click(first);
        fixture.click(second, juce::ModifierKeys::shiftModifier);
        const auto multiple = values(fixture);
        fixture.input.triggerButton(CycleTour::IdBttnSustain);
        REQUIRE(values(fixture) == multiple);
        evidence(fixture, prefix + "-multiple");
        fixture.input.deselectAll(true);
        fixture.click(first);
        fixture.input.triggerButton(CycleTour::IdBttnLoop);
        fixture.drain();
        evidence(fixture, prefix + "-loop-toggle");
        if (fixture.mesh().loopCubes.count(first.vertex->owners[0]) == 0) {
            fixture.input.triggerButton(CycleTour::IdBttnLoop);
            fixture.drain();
            evidence(fixture, prefix + "-loop-on");
        }
        REQUIRE(fixture.mesh().loopCubes.count(first.vertex->owners[0]) == 1);
        fixture.click(second);
        fixture.input.triggerButton(CycleTour::IdBttnSustain);
        fixture.drain();
        evidence(fixture, prefix + "-sustain-toggle");
        for (auto* cube : otherSliceSustains) {
            REQUIRE(fixture.mesh().sustainCubes.count(cube) == 1);
        }
        if (fixture.mesh().sustainCubes.count(second.vertex->owners[0]) == 0) {
            fixture.input.triggerButton(CycleTour::IdBttnSustain);
            fixture.drain();
            evidence(fixture, prefix + "-sustain-on");
        }
        REQUIRE(fixture.mesh().sustainCubes.count(second.vertex->owners[0]) == 1);
        fixture.click(first);
        fixture.input.triggerButton(CycleTour::IdBttnLoop);
        fixture.drain();
        REQUIRE(fixture.mesh().loopCubes.count(first.vertex->owners[0]) == 0);
        evidence(fixture, prefix + "-loop-off");
        fixture.click(second);
        fixture.input.triggerButton(CycleTour::IdBttnSustain);
        fixture.drain();
        REQUIRE(fixture.mesh().sustainCubes.count(second.vertex->owners[0]) == 0);
        evidence(fixture, prefix + "-sustain-off");
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
    }
}

TEST_CASE("Original Envelope inspector synchronizes selected Loop and Sustain after actual scalar callbacks",
          "[cycle][envelope-scalars][original-envelope-scalars]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(LayerGroups::GroupVolume, realtime);
        REQUIRE(fixture.repo.get<CycleMorphDocument>("CycleMorphDocument").setValue(Vertex::Red, 0.9));
        auto& surface = fixture.repo.get<Waveform3D>("Waveform3D");
        REQUIRE(GraphicProductsSource(fixture.repo).prepare(surface.getWindowWidthPixels()).status
                == GraphicProductsSource::Status::Ready);
        REQUIRE(fixture.input.getGraphicSource().prepareCrossSection(
                fixture.repo.getMorphPosition().getMorphPosition(), { 2.5f, 4 }).status
                == EnvelopeGraphicSource::Status::Ready);
        fixture.input.performUpdate(Update);
        fixture.drain();
        fixture.watch.reset();
        const auto hits = fixture.hits();
        const auto find = [&](int vertex) {
            const auto found = std::find_if(hits.begin(), hits.end(), [&](const auto& hit) {
                return fixture.vertexId(hit.vertex) == vertex;
            });
            REQUIRE(found != hits.end());
            return *found;
        };
        // These real shared corners are the sealed valid-marker trace's inputs.
        const auto loop = find(2);
        const auto sustain = find(50);
        fixture.click(loop);
        fixture.input.triggerButton(CycleTour::IdBttnLoop);
        fixture.drain();
        fixture.click(sustain);
        fixture.input.triggerButton(CycleTour::IdBttnSustain);
        fixture.drain();
        REQUIRE(fixture.mesh().loopCubes.count(loop.vertex->owners[0]) == 1);
        REQUIRE(fixture.mesh().sustainCubes.count(sustain.vertex->owners[0]) == 1);

        auto& feedback = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay().parameters();
        const double original = feedback.commandValue(CycDelay::Feedback);
        auto& delay = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
        auto* knob = delay.getKnob<juce::Slider>(CycDelay::Feedback);
        REQUIRE(knob != nullptr);
        delay.sliderDragStarted(knob);
        knob->setValue(original < 0.5 ? 0.73 : 0.21, juce::dontSendNotification);
        delay.sliderValueChanged(knob);
        delay.sliderDragEnded(knob);
        delay.handleUpdateNowIfNeeded();
        juce::Array<const juce::UndoableAction*> prior;
        fixture.watch.getUndoManager().getActionsInCurrentTransaction(prior);
        REQUIRE(prior.size() == 1);
        auto* action = const_cast<ResponsiveUndoableAction*>(
                dynamic_cast<const ResponsiveUndoableAction*>(prior.getFirst()));
        REQUIRE(action != nullptr);
        action->handleUpdateNowIfNeeded();
        const auto prefix = juce::String("scalar-envelope-rt") + juce::String(int(realtime));
        fixture.click(loop);
        scalarGesture(fixture, Vertex::Amp, CycleTour::TargAmpSlider, { 0.21, 0.37 }, prefix + "-loop-amp");
        fixture.click(sustain);
        scalarGesture(fixture, Vertex::Amp, CycleTour::TargAmpSlider, { 0.44, 0.23 }, prefix + "-sustain-amp");
        fixture.click(sustain);
        scalarGesture(fixture, Vertex::Phase, CycleTour::TargPhsSlider, { 0.95, 1.0 }, prefix + "-sustain-phase-pressure");
        REQUIRE(fixture.watch.getUndoManager().canUndo());
        const auto authored = values(fixture);
        fixture.watch.undo();
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        action->handleUpdateNowIfNeeded();
        REQUIRE(feedback.commandValue(CycDelay::Feedback) == original);
        REQUIRE(values(fixture) == authored);
    }
}

TEST_CASE("Original SimpleBass Envelope inspector records accepted Loop and Sustain scalar callbacks",
          "[cycle][envelope-scalars][original-envelope-scalars-accepted]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(LayerGroups::GroupVolume, realtime, "SimpleBass.cyc");
        const auto hits = fixture.hits();
        const auto find = [&](int vertex) {
            const auto found = std::find_if(hits.begin(), hits.end(), [&](const auto& hit) {
                return fixture.vertexId(hit.vertex) == vertex;
            });
            REQUIRE(found != hits.end());
            return *found;
        };
        const auto loop = find(0);
        const auto sustain = find(8);
        fixture.click(loop);
        if (fixture.mesh().loopCubes.count(loop.vertex->owners[0]) == 0) {
            fixture.input.triggerButton(CycleTour::IdBttnLoop);
            fixture.drain();
        }
        fixture.click(sustain);
        if (fixture.mesh().sustainCubes.count(sustain.vertex->owners[0]) == 0) {
            fixture.input.triggerButton(CycleTour::IdBttnSustain);
            fixture.drain();
        }
        REQUIRE(fixture.mesh().loopCubes.count(loop.vertex->owners[0]) == 1);
        REQUIRE(fixture.mesh().sustainCubes.count(sustain.vertex->owners[0]) == 1);
        const auto prefix = juce::String("scalar-simple-bass-rt") + juce::String(int(realtime));
        fixture.click(loop);
        const int loopAccepted = scalarGesture(fixture, Vertex::Amp, CycleTour::TargAmpSlider,
                { 0.21, 0.37 }, prefix + "-loop-amp");
        fixture.click(sustain);
        const int sustainAccepted = scalarGesture(fixture, Vertex::Amp, CycleTour::TargAmpSlider,
                { 0.44, 0.23 }, prefix + "-sustain-amp");
        std::cout << "EnvelopeScalarAcceptance preset=SimpleBass realtime=" << realtime
                  << " loop=" << loopAccepted << " sustain=" << sustainAccepted << '\n';
        REQUIRE(loopAccepted == 2);
        REQUIRE(sustainAccepted == 2);
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
    }
}

TEST_CASE("Original Envelope middle navigation records inherited focus hit release and notifying wheel phases",
          "[cycle][envelope-middle][original-envelope-middle]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(LayerGroups::GroupVolume, realtime);
        const auto presentation = EnvelopeCurvePresentation::viewport();
        fixture.panel.getZoomPanel()->rect = presentation.initialZoom;
        fixture.panel.getZoomPanel()->panelZoomChanged(false);
        const auto hits = fixture.hits();
        REQUIRE(hits.size() >= 2);
        const auto first = hits.front();
        const auto second = hits.back();
        fixture.click(first);
        fixture.click(second, juce::ModifierKeys::shiftModifier);
        REQUIRE(fixture.input.getSelected().size() == 2);
        REQUIRE(fixture.input.selectionCorners.size() == 4);
        // Prepare a real owning waveform after RT-off point release, so the
        // middle release's own original calcIntercepts boundary is observable.
        REQUIRE(fixture.input.getGraphicSource().prepareCrossSection(
                fixture.repo.getMorphPosition().getMorphPosition(), { 2.5f, 4 }).status
                == EnvelopeGraphicSource::Status::Ready);
        fixture.input.performUpdate(Update);
        fixture.drain();
        fixture.watch.reset();
        const auto selected = fixture.input.getSelected();
        const auto before = values(fixture);
        const auto guidePreparations = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
        const auto guideWaveforms = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount();
        const auto prefix = juce::String("middle-envelope-rt") + juce::String(int(realtime));
        fixture.input.mouseMove(fixture.event(first.pixel, false));
        REQUIRE(fixture.input.state.currentVertex == first.vertex);
        viewEvidence(fixture, prefix + "-before");
        const juce::Point<int> start(300, 200);
        fixture.input.mouseDown(middleEvent(fixture, start, start, true));
        REQUIRE(fixture.input.state.actionState == PanelState::MiddleZooming);
        viewEvidence(fixture, prefix + "-down");
        for (int move = 1; move <= 2; ++move) {
            const auto position = start.translated(20 * move, -80 * move);
            fixture.input.mouseDrag(middleEvent(fixture, position, start, true));
            fixture.drain();
            viewEvidence(fixture, prefix + "-move" + juce::String(move));
            if (move == 1) {
                fixture.input.mouseExit(middleEvent(fixture, { -1, -1 }, start, true));
                viewEvidence(fixture, prefix + "-held-exit");
            }
        }
        fixture.input.mouseUp(middleEvent(fixture, start.translated(40, -160), start, false));
        viewEvidence(fixture, prefix + "-release-sync");
        fixture.drain();
        viewEvidence(fixture, prefix + "-release-ui");
        juce::MouseWheelDetails wheel {};
        wheel.deltaY = 1.f;
        fixture.input.mouseWheelMove(middleEvent(fixture, start, start, false), wheel);
        viewEvidence(fixture, prefix + "-wheel");
        REQUIRE(fixture.input.getSelected() == selected);
        REQUIRE(values(fixture) == before);
        REQUIRE_FALSE(fixture.watch.getHaveEdited());
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
        REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == guidePreparations);
        REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount() == guideWaveforms);
    }
}

TEST_CASE("Original Envelope Curve reshape records cached entry live linked scale and prior history",
          "[cycle][envelope-reshape][original-envelope-reshape]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool realtime : { false, true }) {
        for (const bool command : { false, true }) {
            CAPTURE(realtime, command);
            Fixture fixture(LayerGroups::GroupVolume, realtime);
            fixture.panel.getZoomPanel()->rect = EnvelopeCurvePresentation::viewport().initialZoom;
            fixture.panel.getZoomPanel()->panelZoomChanged(false);
            const int links = command ? 0 : 7;
            auto& settings = fixture.repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::LinkYellow) = (links & 1) != 0;
            settings.getGlobalSetting(AppSettings::LinkRed) = (links & 2) != 0;
            settings.getGlobalSetting(AppSettings::LinkBlue) = (links & 4) != 0;
            auto& delay = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay().parameters();
            const double original = delay.commandValue(CycDelay::Feedback);
            auto* prior = command ? &priorDelayAction(fixture) : nullptr;
            const auto prefix = juce::String("reshape-cello-") + (command ? "command" : "near")
                    + "-rt" + juce::String(int(realtime)) + "-links" + juce::String(links);
            reshapeTwice(fixture, reshapeProbe(fixture, command), command, prefix);
            if (prior != nullptr) {
                const auto shaped = values(fixture);
                const double edited = delay.commandValue(CycDelay::Feedback);
                REQUIRE(edited != original);
                fixture.watch.undo();
                REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
                prior->handleUpdateNowIfNeeded();
                REQUIRE(delay.commandValue(CycDelay::Feedback) == original);
                REQUIRE(values(fixture) == shaped);
                fixture.watch.redo();
                REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
                prior->handleUpdateNowIfNeeded();
                REQUIRE(delay.commandValue(CycDelay::Feedback) == edited);
                REQUIRE(values(fixture) == shaped);
            } else {
                REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
            }
        }
    }
    SECTION("Horizontal-only movement records the original Reduce without Curve intent") {
        Fixture fixture(LayerGroups::GroupVolume, true);
        fixture.panel.getZoomPanel()->rect = EnvelopeCurvePresentation::viewport().initialZoom;
        fixture.panel.getZoomPanel()->panelZoomChanged(false);
        reshapeTwice(fixture, reshapeProbe(fixture, false), false, "reshape-cello-horizontal-rt1-links7", true);
    }
}

TEST_CASE("Original Envelope Curve reshape records post-write Loop and Sustain synchronization",
          "[cycle][envelope-reshape][original-envelope-reshape]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(LayerGroups::GroupVolume, realtime, "SimpleBass.cyc");
        fixture.panel.getZoomPanel()->rect = EnvelopeCurvePresentation::viewport().initialZoom;
        fixture.panel.getZoomPanel()->panelZoomChanged(false);
        const auto hits = fixture.hits();
        const auto find = [&](int index) {
            const auto found = std::find_if(hits.begin(), hits.end(), [&](const auto& hit) {
                return fixture.vertexId(hit.vertex) == index;
            });
            REQUIRE(found != hits.end());
            return *found;
        };
        const auto loop = find(0);
        const auto sustain = find(8);
        fixture.click(loop);
        if (fixture.mesh().loopCubes.count(loop.vertex->owners[0]) == 0) {
            fixture.input.triggerButton(CycleTour::IdBttnLoop);
            fixture.drain();
        }
        fixture.click(sustain);
        if (fixture.mesh().sustainCubes.count(sustain.vertex->owners[0]) == 0) {
            fixture.input.triggerButton(CycleTour::IdBttnSustain);
            fixture.drain();
        }
        REQUIRE(fixture.mesh().loopCubes.count(loop.vertex->owners[0]) == 1);
        REQUIRE(fixture.mesh().sustainCubes.count(sustain.vertex->owners[0]) == 1);
        for (const bool fromLoop : { true, false }) {
            CAPTURE(fromLoop);
            const auto hit = fromLoop ? loop : sustain;
            fixture.click(hit);
            // Refresh through the actual source after RT-off click completion;
            // the reshape begins with a real numeric Curve product in both modes.
            REQUIRE(fixture.input.getGraphicSource().prepareCrossSection(
                    fixture.repo.getMorphPosition().getMorphPosition(), { 2.5f, 4 }).status
                    == EnvelopeGraphicSource::Status::Ready);
            fixture.input.performUpdate(Update);
            fixture.drain();
            const auto point = hit.pixel.translated(0, -18);
            fixture.input.mouseMove(fixture.event(point, false, juce::ModifierKeys::commandModifier));
            REQUIRE(fixture.input.state.currentVertex == hit.vertex);
            const auto prefix = juce::String("reshape-simple-bass-") + (fromLoop ? "loop" : "sustain")
                    + "-rt" + juce::String(int(realtime)) + "-links7";
            reshapeTwice(fixture, { point, point }, true, prefix, false, true);
        }
    }
}

TEST_CASE("Original Envelope point drag records cached frames modifiers and inverse history",
          "[cycle][envelope-point-drag][original-envelope-drag]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool realtime : { false, true }) {
        for (const bool axes : { false, true }) {
            CAPTURE(realtime, axes);
            Fixture fixture(LayerGroups::GroupVolume, realtime);
            auto& settings = fixture.repo.get<Settings>("Settings");
            for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
                settings.getGlobalSetting(key) = !axes;
            }
            settings.getGlobalSetting(AppSettings::SnapMode) = axes;
            auto hits = fixture.hits();
            hits.erase(std::remove_if(hits.begin(), hits.end(), [&](const auto& hit) {
                return hit.vertex->getNumOwners() == 0
                        || fixture.mesh().loopCubes.count(hit.vertex->owners[0]) != 0
                        || fixture.mesh().sustainCubes.count(hit.vertex->owners[0]) != 0;
            }), hits.end());
            REQUIRE(hits.size() >= 2);
            const auto cached = axes ? hits[1] : hits.front();
            const auto pressed = hits[1];
            const int vertical = pressed.vertex->values[Vertex::Amp] > 0.5f ? 1 : -1;
            const std::array<int, 2> keys { axes ? juce::ModifierKeys::commandModifier : 0,
                    axes ? juce::ModifierKeys::altModifier | juce::ModifierKeys::shiftModifier : 0 };
            const std::array<juce::Point<int>, 2> positions {
                pressed.pixel.translated(13, vertical * 16),
                pressed.pixel.translated(axes ? 340 : 26, vertical * 29)
            };
            const auto prefix = juce::String("drag-cello-") + (axes ? "snap-axes-limits" : "cached")
                    + "-rt" + juce::String(int(realtime)) + "-links" + (axes ? "0" : "7");
            dragTwice(fixture, cached, pressed, positions, keys, prefix, true);
        }
    }
}

TEST_CASE("Original Envelope point drag records Loop Sustain sliding and post-write synchronization",
          "[cycle][envelope-point-drag][original-envelope-drag]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool realtime : { false, true }) {
        for (const bool fromLoop : { true, false }) {
            CAPTURE(realtime, fromLoop);
            Fixture fixture(LayerGroups::GroupVolume, realtime, "SimpleBass.cyc");
            const auto hits = fixture.hits();
            const auto find = [&](int index) {
                const auto found = std::find_if(hits.begin(), hits.end(), [&](const auto& hit) {
                    return fixture.vertexId(hit.vertex) == index;
                });
                REQUIRE(found != hits.end());
                return *found;
            };
            const auto loop = find(0);
            const auto sustain = find(8);
            fixture.click(loop);
            if (fixture.mesh().loopCubes.count(loop.vertex->owners[0]) == 0) {
                fixture.input.triggerButton(CycleTour::IdBttnLoop);
                fixture.drain();
            }
            fixture.click(sustain);
            if (fixture.mesh().sustainCubes.count(sustain.vertex->owners[0]) == 0) {
                fixture.input.triggerButton(CycleTour::IdBttnSustain);
                fixture.drain();
            }
            REQUIRE(fixture.mesh().loopCubes.count(loop.vertex->owners[0]) == 1);
            REQUIRE(fixture.mesh().sustainCubes.count(sustain.vertex->owners[0]) == 1);
            const auto hit = fromLoop ? loop : sustain;
            fixture.click(hit);
            REQUIRE(fixture.input.getGraphicSource().prepareCrossSection(
                    fixture.repo.getMorphPosition().getMorphPosition(), { 2.5f, 4 }).status
                    == EnvelopeGraphicSource::Status::Ready);
            fixture.input.performUpdate(Update);
            fixture.drain();
            fixture.watch.reset();
            const int vertical = hit.vertex->values[Vertex::Amp] > 0.5f ? 1 : -1;
            const std::array<juce::Point<int>, 2> positions {
                hit.pixel.translated(12, vertical * 16), hit.pixel.translated(480, vertical * 29)
            };
            const std::array<int, 2> keys { 0, juce::ModifierKeys::altModifier };
            const auto prefix = juce::String("drag-simple-bass-") + (fromLoop ? "loop" : "sustain")
                    + "-rt" + juce::String(int(realtime)) + "-links7";
            dragTwice(fixture, hit, hit, positions, keys, prefix, false);
        }
    }
}

TEST_CASE("Original Envelope marquee retains cumulative hits through shrink removal and release",
          "[cycle][envelope-group][original-envelope-group]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(LayerGroups::GroupVolume, realtime);
        const auto before = values(fixture);
        const auto start = fixture.pixel(0.f, 1.f);
        const auto expandedPixel = fixture.pixel(1.39f, 0.f).translated(0, 1);
        const auto shrunkPixel = fixture.pixel(0.25f, 0.8f);
        const int shift = juce::ModifierKeys::shiftModifier;
        const int right = juce::ModifierKeys::rightButtonModifier;
        DragNotifications notifications(fixture, true);
        const GroupRecipe recipe { start, -1, {}, MeshOperationDiagnostics::counts(), notifications };
        const auto prefix = juce::String("group-marquee-rt") + juce::String(int(realtime));
        groupEvidence(fixture, recipe, start, 0, shift, prefix + "-before");
        fixture.input.mouseMove(groupEvent(fixture, start, start, 0, shift));
        fixture.input.mouseDown(groupEvent(fixture, start, start, right, shift));
        REQUIRE(fixture.input.state.actionState == PanelState::BoxSelecting);
        groupEvidence(fixture, recipe, start, right, shift, prefix + "-down");
        fixture.input.mouseDrag(groupEvent(fixture, expandedPixel, start, right, shift));
        const auto expanded = fixture.input.getSelected();
        REQUIRE(expanded.size() >= 3);
        groupEvidence(fixture, recipe, expandedPixel, right, shift, prefix + "-expand-sync");
        fixture.drain();
        groupEvidence(fixture, recipe, expandedPixel, right, shift, prefix + "-expand-ui");
        fixture.input.mouseDrag(groupEvent(fixture, shrunkPixel, start, right, shift));
        REQUIRE(fixture.input.getSelected() == expanded);
        groupEvidence(fixture, recipe, shrunkPixel, right, shift, prefix + "-shrink-sync");
        fixture.drain();
        groupEvidence(fixture, recipe, shrunkPixel, right, shift, prefix + "-shrink-ui");
        fixture.input.mouseUp(groupEvent(fixture, shrunkPixel, start, 0, shift));
        groupEvidence(fixture, recipe, shrunkPixel, 0, shift, prefix + "-release-sync");
        fixture.drain();
        groupEvidence(fixture, recipe, shrunkPixel, 0, shift, prefix + "-release-ui");
        REQUIRE(fixture.input.selectionCorners.size() == 4);
        const int remove = shift | juce::ModifierKeys::commandModifier;
        fixture.input.mouseMove(groupEvent(fixture, start, start, 0, remove));
        fixture.input.mouseDown(groupEvent(fixture, start, start, right, remove));
        REQUIRE(fixture.input.state.actionState == PanelState::BoxSelecting);
        groupEvidence(fixture, recipe, start, right, remove, prefix + "-remove-down");
        fixture.input.mouseDrag(groupEvent(fixture, expandedPixel, start, right, remove));
        REQUIRE(fixture.input.getSelected().empty());
        groupEvidence(fixture, recipe, expandedPixel, right, remove, prefix + "-remove-sync");
        fixture.input.mouseUp(groupEvent(fixture, expandedPixel, start, 0, remove));
        fixture.drain();
        groupEvidence(fixture, recipe, expandedPixel, 0, remove, prefix + "-remove-release");
        if (realtime) {
            fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = 1;
            fixture.input.mouseMove(groupEvent(fixture, start, start, 0, shift));
            fixture.input.mouseDown(groupEvent(fixture, start, start, juce::ModifierKeys::leftButtonModifier, shift));
            REQUIRE(fixture.input.state.actionState == PanelState::BoxSelecting);
            groupEvidence(fixture, recipe, start, juce::ModifierKeys::leftButtonModifier, shift, prefix + "-alternate-down");
            fixture.input.mouseDrag(groupEvent(fixture, expandedPixel, start, juce::ModifierKeys::leftButtonModifier, shift));
            fixture.input.mouseUp(groupEvent(fixture, expandedPixel, start, 0, shift));
            fixture.drain();
            REQUIRE(fixture.input.getSelected() == expanded);
            groupEvidence(fixture, recipe, expandedPixel, 0, shift, prefix + "-alternate-release");
            fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = 0;
            const auto centre = fixture.input.finalSelection.getCentre();
            fixture.input.mouseMove(groupEvent(fixture, centre, centre, 0));
            fixture.input.mouseDown(groupEvent(fixture, centre, centre, right));
            REQUIRE(fixture.input.getSelected().empty());
            REQUIRE(fixture.input.selectionCorners.empty());
            groupEvidence(fixture, recipe, centre, right, 0, prefix + "-right-clear");
        }
        REQUIRE(values(fixture) == before);
        REQUIRE_FALSE(fixture.watch.getHaveEdited());
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
    }
}

TEST_CASE("Original Envelope five handles record aliases pivots collider history and marker completion",
          "[cycle][envelope-group][original-envelope-group]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (int edge = 0; edge < 5; ++edge) {
        const bool realtime = edge % 2 != 0 || edge == 4;
        const int links = edge == 2 || edge == 4 ? 0 : 7;
        CAPTURE(edge, realtime, links);
        Fixture fixture(LayerGroups::GroupVolume, realtime);
        for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
            fixture.repo.get<Settings>("Settings").getGlobalSetting(key) = links != 0;
        }
        selectGroup(fixture);
        if (edge == 0) {
            const auto* first = fixture.input.getSelected().front();
            REQUIRE(fixture.repo.get<CycleMorphDocument>("CycleMorphDocument").setValue(
                    Vertex::Blue, first->values[Vertex::Blue] < 0.5f ? 0.95 : 0.05));
            auto& surface = fixture.repo.get<Waveform3D>("Waveform3D");
            REQUIRE(GraphicProductsSource(fixture.repo).prepare(surface.getWindowWidthPixels()).status
                    == GraphicProductsSource::Status::Ready);
            REQUIRE(fixture.input.getGraphicSource().prepareCrossSection(
                    fixture.repo.getMorphPosition().getMorphPosition(), { 2.5f, 4 }).status
                    == EnvelopeGraphicSource::Status::Ready);
            fixture.input.performUpdate(Update);
            fixture.drain();
            std::optional<Hit> additional;
            const auto snapshot = fixture.input.rasterizerSnapshot();
            const int shift = juce::ModifierKeys::shiftModifier;
            for (std::size_t index = 0; index < snapshot.intercepts().size() && !additional; ++index) {
                for (const float amplitude : { 0.03f, 0.97f }) {
                    const auto pixel = fixture.pixel(snapshot.intercepts()[index].x, amplitude);
                    fixture.input.mouseMove(fixture.event(pixel, false, shift));
                    auto* vertex = fixture.input.state.currentVertex;
                    const auto& selected = fixture.input.getSelected();
                    if (vertex == nullptr || fixture.input.state.currentCube == nullptr
                            || std::find(selected.begin(), selected.end(), vertex) != selected.end()) {
                        continue;
                    }
                    auto* owner = fixture.input.getClosestLine(vertex);
                    if (owner != nullptr && std::any_of(selected.begin(), selected.end(), [&](auto* chosen) {
                            return fixture.input.getClosestLine(chosen) == owner;
                        })) {
                        additional = Hit { pixel, vertex, fixture.input.state.currentCube, int(index) };
                        break;
                    }
                }
            }
            REQUIRE(additional.has_value());
            auto& settings = fixture.repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::SelectWithRight) = 1;
            fixture.input.mouseMove(groupEvent(fixture, additional->pixel, additional->pixel, 0, shift));
            REQUIRE(fixture.input.state.currentVertex == additional->vertex);
            fixture.input.mouseDown(groupEvent(fixture, additional->pixel, additional->pixel,
                    juce::ModifierKeys::rightButtonModifier, shift));
            REQUIRE(fixture.input.state.actionState == PanelState::ClickSelecting);
            fixture.input.mouseUp(groupEvent(fixture, additional->pixel, additional->pixel, 0, shift));
            settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
            fixture.drain();
            std::set<Vertex*> unique;
            for (const auto& frame : fixture.input.state.selectedFrame) {
                unique.insert(frame.vert);
            }
            REQUIRE(unique.size() < fixture.input.state.selectedFrame.size());
            fixture.watch.reset();
        }
        const auto prefix = juce::String("group-cello-handle") + juce::String(edge)
                + "-rt" + juce::String(int(realtime)) + "-links" + juce::String(links) + "-fresh";
        groupHandleTwice(fixture, edge, edge == 2, edge == 4, prefix, edge == 2);
    }
    for (const int warmup : { 1, 2 }) {
        CAPTURE(warmup);
        Fixture fixture(LayerGroups::GroupVolume, true);
        for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
            fixture.repo.get<Settings>("Settings").getGlobalSetting(key) = 0;
        }
        selectGroup(fixture);
        groupColliderWarmup(fixture, warmup);
        const auto prefix = juce::String("group-cello-handle4-rt1-links0-") + (warmup == 1 ? "point" : "scalar");
        groupHandleTwice(fixture, 4, false, true, prefix);
    }
    for (const bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(LayerGroups::GroupVolume, realtime, "SimpleBass.cyc");
        const auto hits = fixture.hits();
        const auto find = [&](int index) {
            const auto found = std::find_if(hits.begin(), hits.end(), [&](const auto& hit) {
                return fixture.vertexId(hit.vertex) == index;
            });
            REQUIRE(found != hits.end());
            return *found;
        };
        const auto loop = find(0);
        const auto sustain = find(8);
        fixture.click(loop);
        if (fixture.mesh().loopCubes.count(loop.vertex->owners[0]) == 0) {
            fixture.input.triggerButton(CycleTour::IdBttnLoop);
            fixture.drain();
        }
        fixture.click(sustain);
        if (fixture.mesh().sustainCubes.count(sustain.vertex->owners[0]) == 0) {
            fixture.input.triggerButton(CycleTour::IdBttnSustain);
            fixture.drain();
        }
        REQUIRE(fixture.mesh().loopCubes.count(loop.vertex->owners[0]) == 1);
        REQUIRE(fixture.mesh().sustainCubes.count(sustain.vertex->owners[0]) == 1);
        const auto ordinary = find(16);
        REQUIRE_FALSE(ordinary.vertex->isOwnedBy(loop.vertex->owners[0]));
        REQUIRE_FALSE(ordinary.vertex->isOwnedBy(sustain.vertex->owners[0]));
        fixture.input.deselectAll();
        fixture.click(loop);
        fixture.click(ordinary, juce::ModifierKeys::shiftModifier);
        REQUIRE(fixture.input.getSelected().size() == 2);
        REQUIRE(fixture.input.getGraphicSource().prepareCrossSection(
                fixture.repo.getMorphPosition().getMorphPosition(), { 2.5f, 4 }).status
                == EnvelopeGraphicSource::Status::Ready);
        fixture.input.performUpdate(Update);
        fixture.drain();
        fixture.watch.reset();
        const auto prefix = juce::String("group-simple-bass-handle4-loop-sync-rt") + juce::String(int(realtime)) + "-links7";
        groupHandleTwice(fixture, 4, false, false, prefix, false, 5, true);
    }
}

TEST_CASE("Original Envelope creation records full Time poles continued dragging and separate inverse history",
          "[cycle][envelope-membership][original-envelope-membership]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(LayerGroups::GroupVolume, realtime);
        fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = realtime;
        const auto prefix = juce::String("membership-create-cello-rt") + juce::String(int(realtime))
                + "-alternate" + juce::String(int(realtime));
        membershipCreation(fixture, false, prefix, !realtime);
    }
    Fixture fixture(LayerGroups::GroupVolume, true);
    membershipCreation(fixture, true, "membership-reject-cello-rt1", false);
}

TEST_CASE("Original Envelope selected deletion records actual marker pruning and topology undo",
          "[cycle][envelope-membership][original-envelope-membership]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const int marker : { -1, 0, 1 }) {
        const bool realtime = marker == 1;
        CAPTURE(marker, realtime);
        Fixture fixture(LayerGroups::GroupVolume, realtime, marker < 0 ? "Cello.cyc" : "SimpleBass.cyc");
        const auto hits = fixture.hits();
        REQUIRE_FALSE(hits.empty());
        Hit selected;
        if (marker < 0) {
            const auto found = std::find_if(hits.begin(), hits.end(), [&](const auto& hit) {
                return std::none_of(hit.vertex->owners.begin(), hit.vertex->owners.end(), [&](auto* owner) {
                    return fixture.mesh().loopCubes.count(owner) != 0
                            || fixture.mesh().sustainCubes.count(owner) != 0;
                });
            });
            REQUIRE(found != hits.end());
            selected = *found;
        } else {
            const auto find = [&](int id) {
                const auto found = std::find_if(hits.begin(), hits.end(), [&](const auto& hit) {
                    return fixture.vertexId(hit.vertex) == id;
                });
                REQUIRE(found != hits.end());
                return *found;
            };
            const auto loop = find(0);
            const auto sustain = find(8);
            fixture.click(loop);
            if (fixture.mesh().loopCubes.count(loop.vertex->owners[0]) == 0) {
                fixture.input.triggerButton(CycleTour::IdBttnLoop);
                fixture.drain();
            }
            fixture.input.deselectAll();
            fixture.click(sustain);
            if (fixture.mesh().sustainCubes.count(sustain.vertex->owners[0]) == 0) {
                fixture.input.triggerButton(CycleTour::IdBttnSustain);
                fixture.drain();
            }
            REQUIRE(fixture.mesh().loopCubes.count(loop.vertex->owners[0]) == 1);
            REQUIRE(fixture.mesh().sustainCubes.count(sustain.vertex->owners[0]) == 1);
            fixture.input.deselectAll();
            selected = marker == 0 ? loop : sustain;
        }
        fixture.click(selected);
        fixture.drain();
        fixture.watch.reset();
        auto& delay = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay().parameters();
        const double originalDelay = delay.commandValue(CycDelay::Feedback);
        auto* prior = marker < 0 ? &priorDelayAction(fixture) : nullptr;
        const double editedDelay = delay.commandValue(CycDelay::Feedback);
        const auto originalLoop = fixture.mesh().loopCubes;
        const auto originalSustain = fixture.mesh().sustainCubes;
        DragNotifications notifications(fixture, true);
        const int key = realtime ? juce::KeyPress::backspaceKey : juce::KeyPress::deleteKey;
        MembershipRecipe recipe { 2, selected.pixel, key, fixture.mesh().getVerts(), fixture.mesh().getCubes(),
                                  values(fixture), MeshOperationDiagnostics::counts(), notifications, {} };
        const auto prefix = juce::String("membership-delete-") + (marker < 0 ? "cello-ordinary" :
                marker == 0 ? "simple-bass-loop" : "simple-bass-sustain") + "-rt" + juce::String(int(realtime));
        membershipEvidence(fixture, recipe, selected.pixel, 0, prefix + "-before");
        membershipKey(fixture, key);
        REQUIRE(fixture.mesh().getNumCubes() < int(recipe.cubes.size()));
        REQUIRE(fixture.mesh().getNumVerts() < int(recipe.vertices.size()));
        REQUIRE(fixture.input.getSelected().empty());
        recipe.actions = membershipActions(fixture);
        REQUIRE(recipe.actions.size() == 2);
        membershipEvidence(fixture, recipe, selected.pixel, 0, prefix + "-delete-sync");
        membershipRoles(fixture, recipe, selected.pixel, prefix + "-delete");
        const auto remainingVertices = fixture.mesh().getVerts();
        const auto remainingCubes = fixture.mesh().getCubes();
        const auto remainingValues = values(fixture);
        for (const auto* markers : { &fixture.mesh().loopCubes, &fixture.mesh().sustainCubes }) {
            for (auto* cube : *markers) {
                REQUIRE(std::find(remainingCubes.begin(), remainingCubes.end(), cube) != remainingCubes.end());
            }
        }
        fixture.watch.undo();
        REQUIRE(fixture.mesh().getVerts() == recipe.vertices);
        REQUIRE(fixture.mesh().getCubes() == recipe.cubes);
        REQUIRE(values(fixture) == recipe.values);
        membershipEvidence(fixture, recipe, selected.pixel, 0, prefix + "-undo-sync");
        membershipRoles(fixture, recipe, selected.pixel, prefix + "-undo", true);
        std::cout << "EnvelopeMembershipMarkerUndo " << prefix
                  << " loopRestored=" << (fixture.mesh().loopCubes == originalLoop)
                  << " sustainRestored=" << (fixture.mesh().sustainCubes == originalSustain) << '\n';
        if (prior != nullptr) {
            REQUIRE(delay.commandValue(CycDelay::Feedback) == editedDelay);
            fixture.watch.undo();
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            prior->handleUpdateNowIfNeeded();
            REQUIRE(delay.commandValue(CycDelay::Feedback) == originalDelay);
            membershipEvidence(fixture, recipe, selected.pixel, 0, prefix + "-undo-delay");
            fixture.watch.redo();
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            prior->handleUpdateNowIfNeeded();
            REQUIRE(delay.commandValue(CycDelay::Feedback) == editedDelay);
            membershipEvidence(fixture, recipe, selected.pixel, 0, prefix + "-redo-delay");
        }
        fixture.watch.redo();
        REQUIRE(fixture.mesh().getVerts() == remainingVertices);
        REQUIRE(fixture.mesh().getCubes() == remainingCubes);
        REQUIRE(values(fixture) == remainingValues);
        membershipEvidence(fixture, recipe, selected.pixel, 0, prefix + "-redo-sync");
        membershipRoles(fixture, recipe, selected.pixel, prefix + "-redo");
        requireNoMembershipCopies(recipe);
    }
    membershipEmptyRecovery();
}

TEST_CASE("Original Envelope Pencil Edit records linked values marker independence and inherited endings",
          "[cycle][envelope-pencil][original-envelope-pencil]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool reverse : { false, true }) {
        Fixture fixture(LayerGroups::GroupVolume, reverse);
        for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
            fixture.repo.get<Settings>("Settings").getGlobalSetting(key) = !reverse;
        }
        const auto prefix = reverse ? "pencil-edit-cello-rt1-links0-reverse" : "pencil-edit-cello-rt0-links7-forward";
        pencilStroke(fixture, false, fixture.pixel(reverse ? 0.95f : 0.1f, reverse ? 0.4f : 0.2f),
                { fixture.pixel(reverse ? 0.5f : 0.55f, reverse ? 0.7f : 0.8f),
                  fixture.pixel(reverse ? 0.05f : 0.95f, reverse ? 0.2f : 0.4f) }, prefix, !reverse);
    }
    {
        Fixture fixture(LayerGroups::GroupVolume, false, "SimpleBass.cyc");
        const auto markers = selectPencilLoop(fixture);
        pencilStroke(fixture, false, fixture.pixel(0.05f, 0.2f),
                { fixture.pixel(0.28f, 0.6f), fixture.pixel(0.33f, 0.4f) },
                "pencil-edit-simple-bass-rt0-loop-selected", false, false, markers);
    }
    {
        Fixture fixture(LayerGroups::GroupVolume, false);
        pencilStroke(fixture, false, fixture.pixel(0.1f, 0.2f),
                { fixture.pixel(0.55f, 0.8f), fixture.pixel(0.95f, 0.4f) },
                "pencil-edit-cello-tool-selector", false, true);
    }
    {
        Fixture fixture(LayerGroups::GroupVolume, true);
        PencilProbe probe(fixture, false);
        const auto start = fixture.pixel(0.2f, 0.2f);
        const auto before = fixture.input.rasterizerSnapshot();
        REQUIRE(std::none_of(before.intercepts().begin(), before.intercepts().end(), [&](const auto& point) {
            return point.x == fixture.panel.invertScaleX(start.x);
        }));
        pencilEvidence(probe, start, start, 0, PencilPhase::Before, "pencil-edit-vertical-before");
        fixture.input.mouseDown(groupEvent(fixture, start, start, juce::ModifierKeys::leftButtonModifier));
        REQUIRE(probe.pending());
        pencilEvidence(probe, start, start, juce::ModifierKeys::leftButtonModifier,
                PencilPhase::Down, "pencil-edit-vertical-down");
        int move {};
        for (const float amplitude : { 0.8f, 0.4f }) {
            const auto current = fixture.pixel(0.2f, amplitude);
            fixture.input.mouseDrag(groupEvent(fixture, current, start, juce::ModifierKeys::leftButtonModifier));
            REQUIRE(values(fixture) == probe.original);
            fixture.drain();
            pencilEvidence(probe, current, start, juce::ModifierKeys::leftButtonModifier,
                    PencilPhase::Move, "pencil-edit-vertical-move" + juce::String(++move));
        }
        fixture.input.mouseUp(groupEvent(fixture, start, start, 0));
        fixture.drain();
        REQUIRE(values(fixture) == probe.original);
        REQUIRE_FALSE(probe.pending());
        REQUIRE_FALSE(fixture.watch.getHaveEdited());
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
        pencilEvidence(probe, start, start, 0, PencilPhase::Release, "pencil-edit-vertical-release");
    }
}

TEST_CASE("Original Envelope Pencil Create records fitted full Time cubes range replacement and actual tool loss",
          "[cycle][envelope-pencil][original-envelope-pencil]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    {
        Fixture fixture(LayerGroups::GroupVolume, true);
        pencilStroke(fixture, true, fixture.pixel(0.1f, 0.2f),
                { fixture.pixel(0.55f, 0.8f), fixture.pixel(0.95f, 0.4f) },
                "pencil-create-cello-rt1-links7-forward");
    }
    {
        Fixture fixture(LayerGroups::GroupVolume, false, "SimpleBass.cyc");
        selectPencilLoop(fixture);
        pencilStroke(fixture, true, fixture.pixel(0.1f, 0.2f),
                { fixture.pixel(0.55f, 0.8f), fixture.pixel(0.95f, 0.4f) },
                "pencil-create-simple-bass-rt0-loop-selected");
    }
    {
        Fixture fixture(LayerGroups::GroupVolume, false);
        pencilStroke(fixture, true, fixture.pixel(0.1f, 0.2f),
                { fixture.pixel(0.55f, 0.8f), fixture.pixel(0.95f, 0.4f) },
                "pencil-create-cello-tool-selector", false, true);
    }
}

namespace {

using OriginalEnvelopeSelector = MeshSelector<EnvelopeMesh>;
using OriginalEnvelopeCatalog = MeshPresetCatalog<EnvelopeMesh>;

struct ChooserSelector {
    using Type = std::unique_ptr<OriginalEnvelopeSelector> Envelope2D::*;
    friend Type groupMember(ChooserSelector);
};

struct ChooserCatalog {
    using Type = OriginalEnvelopeCatalog OriginalEnvelopeSelector::*;
    friend Type groupMember(ChooserCatalog);
};

struct ChooserClient {
    using Type = Ref<MeshSelectionClient<EnvelopeMesh>> OriginalEnvelopeSelector::*;
    friend Type groupMember(ChooserClient);
};

struct ChooserContentDirectory {
    using Type = juce::String Directories::*;
    friend Type groupMember(ChooserContentDirectory);
};

struct ChooserRasterRequest {
    using Type = Rasterization::RasterizationRequest EnvRasterizer::*;
    friend Type groupMember(ChooserRasterRequest);
};

template struct GroupPrivateRead<ChooserSelector, &Envelope2D::meshSelector>;
template struct GroupPrivateRead<ChooserCatalog, &OriginalEnvelopeSelector::catalog>;
template struct GroupPrivateRead<ChooserClient, &OriginalEnvelopeSelector::client>;
template struct GroupPrivateRead<ChooserContentDirectory, &Directories::contentDir>;
template struct GroupPrivateRead<ChooserRasterRequest, &EnvRasterizer::request>;

struct ChooserMenuRow {
    juce::String path;
    int id {};
    bool enabled {};
    bool separator {};
    bool category {};
    bool custom {};
};

void chooserMenuRows(const juce::PopupMenu& menu, const juce::String& parent,
                     std::vector<ChooserMenuRow>& rows) {
    juce::PopupMenu::MenuItemIterator iterator(menu);
    while (iterator.next()) {
        const auto& item = iterator.getItem();
        const auto path = parent.isEmpty() ? item.text : parent + "/" + item.text;
        rows.push_back({ path, item.itemID, item.isEnabled, item.isSeparator,
                         item.subMenu != nullptr, item.customComponent != nullptr });
        if (item.subMenu != nullptr) {
            chooserMenuRows(*item.subMenu, path, rows);
        }
    }
}

std::vector<Values> chooserValues(const Mesh& mesh) {
    std::vector<Values> result(mesh.getVerts().size());
    for (std::size_t index = 0; index < result.size(); ++index) {
        std::memcpy(result[index].data(), mesh.getVerts()[index]->values, sizeof(Values));
    }
    return result;
}

struct ChooserCubeSnapshot {
    std::array<int, VertCube::numVerts> corners;
    std::array<int, Vertex::numElements> guides;
    Values gains;

    bool operator==(const ChooserCubeSnapshot& other) const {
        return corners == other.corners && guides == other.guides && gains == other.gains;
    }
};

std::vector<ChooserCubeSnapshot> chooserTopology(const Mesh& mesh) {
    std::vector<ChooserCubeSnapshot> result(mesh.getCubes().size());
    for (std::size_t index = 0; index < result.size(); ++index) {
        const auto* cube = mesh.getCubes()[index];
        auto& saved = result[index];
        for (int corner = 0; corner < VertCube::numVerts; ++corner) {
            const auto found = std::find(mesh.getVerts().begin(), mesh.getVerts().end(), cube->getVertex(corner));
            REQUIRE(found != mesh.getVerts().end());
            saved.corners[corner] = int(found - mesh.getVerts().begin());
        }
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            saved.guides[dimension] = cube->guideCurveAt(dimension);
            saved.gains[dimension] = cube->guideCurveGainAt(dimension);
        }
    }
    return result;
}

std::vector<int> chooserMarkerOrdinals(const EnvelopeMesh& mesh, const std::set<VertCube*>& markers) {
    std::vector<int> result;
    for (const auto* cube : markers) {
        const auto found = std::find(mesh.getCubes().begin(), mesh.getCubes().end(), cube);
        REQUIRE(found != mesh.getCubes().end());
        result.push_back(int(found - mesh.getCubes().begin()));
    }
    std::sort(result.begin(), result.end());
    return result;
}

// Literal observations over the actual widget/client. The temporary content
// root isolates Save and installed/user discovery; repository catalog is intact.
struct ChooserProbe {
    explicit ChooserProbe(Fixture& fixture) :
            fixture          (fixture)
        ,   selector         (*(fixture.panel.*groupMember(ChooserSelector {})))
        ,   directories      (fixture.repo.get<Directories>("Directories"))
        ,   previousContent  (directories.*groupMember(ChooserContentDirectory {}))
        ,   content          (juce::File::getSpecialLocation(juce::File::tempDirectory)
                                      .getNonexistentChildFile("cycle-envelope-chooser", {}, false))
        ,   retained         (fixture.input.rasterizerSnapshot())
        ,   baseline         (MeshOperationDiagnostics::counts())
        ,   nextVertexId     (int(fixture.vertexIds.size()))
        ,   nextCubeId       (int(fixture.cubeIds.size())) {
        REQUIRE(content.createDirectory().wasOk());
        directories.*groupMember(ChooserContentDirectory {}) = content.getFullPathName();
        remember(durable());
    }

    ~ChooserProbe() {
        selector.stopTimer(OriginalEnvelopeSelector::RevertTimer);
        // End any borrowed binding while candidates still live, then let the
        // real selector retire its client before releasing the catalog.
        selector.revert();
        selector.destroyMeshes();
        directories.*groupMember(ChooserContentDirectory {}) = previousContent;
        content.deleteRecursively();
    }

    OriginalEnvelopeCatalog& catalog() { return selector.*groupMember(ChooserCatalog {}); }
    MeshSelectionClient<EnvelopeMesh>& client() { return *(selector.*groupMember(ChooserClient {})); }
    MeshLibrary& library() { return fixture.repo.get<MeshLibrary>("MeshLibrary"); }
    EnvelopeMesh* durable() { return library().getCurrentEnvMesh(fixture.group); }
    EnvelopeMesh* bound() { return dynamic_cast<EnvelopeMesh*>(fixture.input.getMesh()); }

    void remember(const EnvelopeMesh* mesh) {
        if (mesh == nullptr) {
            return;
        }
        if (meshes.find(mesh) == meshes.end()) {
            meshes.emplace(mesh, nextMeshId++);
        }
        for (const auto* vertex : mesh->getVerts()) {
            if (fixture.vertexIds.find(vertex) == fixture.vertexIds.end()) {
                fixture.vertexIds.emplace(vertex, nextVertexId++);
            }
        }
        for (const auto* cube : mesh->getCubes()) {
            if (fixture.cubeIds.find(cube) == fixture.cubeIds.end()) {
                fixture.cubeIds.emplace(cube, nextCubeId++);
            }
        }
    }

    void beforeTopology(bool replacesMesh) {
        // A raw publication can still reference the previous topology at sync.
        // Retain its literal identities before the command retires that storage.
        remember(bound());
        pinnedRaw = fixture.input.rasterizerSnapshot();
        pinnedRawCubes.clear();
        for (const auto& intercept : pinnedRaw.intercepts()) {
            pinnedRawCubes.emplace(intercept.cube, fixture.cubeId(intercept.cube));
        }
        const auto* mesh = durable();
        for (const auto* vertex : mesh->getVerts()) {
            fixture.vertexIds.erase(vertex);
        }
        for (const auto* cube : mesh->getCubes()) {
            fixture.cubeIds.erase(cube);
        }
        if (replacesMesh) {
            meshes.erase(mesh);
        }
    }

    int meshId(const EnvelopeMesh* mesh) const {
        const auto found = meshes.find(mesh);
        return found == meshes.end() ? -1 : found->second;
    }

    int entry(const juce::String& label) {
        const auto found = std::find_if(catalog().entries().begin(), catalog().entries().end(),
                [&](const auto& item) { return item.label == label; });
        REQUIRE(found != catalog().entries().end());
        return found->id;
    }

    void open() {
        // A real reopened popup eagerly rebuilds its catalog. Retire those
        // identities before allocation can reuse the previous addresses.
        for (const auto& entry : catalog().entries()) {
            const auto* mesh = entry.preview.get();
            meshes.erase(mesh);
            for (const auto* vertex : mesh->getVerts()) {
                fixture.vertexIds.erase(vertex);
            }
            for (const auto* cube : mesh->getCubes()) {
                fixture.cubeIds.erase(cube);
            }
        }
        selector.prepareForPopup();
        candidateId = 0;
        REQUIRE(selector.getCurrentClientMesh() == durable());
        REQUIRE(bound() == durable());
        REQUIRE(!catalog().entries().empty());
        rows.clear();
        chooserMenuRows(selector.menu, {}, rows);
        for (const int absent : { OriginalEnvelopeSelector::MeshOpen, OriginalEnvelopeSelector::MeshDouble }) {
            REQUIRE(std::none_of(rows.begin(), rows.end(), [absent](const auto& row) { return row.id == absent; }));
        }
        REQUIRE(selector.horizontal);
    }

    void role(juce::MemoryOutputStream& bytes, const EnvelopeMesh* mesh) {
        bytes.writeInt(meshId(mesh));
        if (mesh == nullptr) {
            return;
        }
        bytes.writeString(mesh->getName());
        bytes.writeInt(int(mesh->getVerts().size()));
        for (const auto* vertex : mesh->getVerts()) {
            bytes.writeInt(fixture.vertexId(vertex));
            for (const float value : vertex->values) {
                bytes.writeFloat(value);
            }
            bytes.writeInt(vertex->getNumOwners());
            for (const auto* owner : vertex->owners) {
                bytes.writeInt(fixture.cubeId(owner));
            }
        }
        bytes.writeInt(mesh->getNumCubes());
        for (const auto* cube : mesh->getCubes()) {
            bytes.writeInt(fixture.cubeId(cube));
            for (const auto* vertex : cube->lineVerts) {
                bytes.writeInt(fixture.vertexId(vertex));
            }
            for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                bytes.writeInt(cube->guideCurveAt(dimension));
                bytes.writeFloat(cube->guideCurveGainAt(dimension));
            }
        }
        markerSet(bytes, fixture, mesh->loopCubes);
        markerSet(bytes, fixture, mesh->sustainCubes);
    }

    void capture(const juce::String& name, int operation, int commandResult = -1) {
        auto* displayed = bound();
        auto* owned = durable();
        auto* candidate = candidateId > 0 ? catalog().preview(candidateId) : nullptr;
        for (const auto* mesh : { owned, candidate, displayed }) {
            remember(mesh);
        }
        // Fixture.mesh/getCurrentMesh retain C1's qualified durable getter.
        // Primary V1 therefore has durable structure plus actual bound raw;
        // the explicit sidecar roles describe both geometries without relabeling.
        const auto raw = fixture.input.rasterizerSnapshot();
        evidence(fixture, name, [this, raw](const VertCube* cube) {
            if (&raw.intercepts() == &pinnedRaw.intercepts()) {
                const auto found = pinnedRawCubes.find(cube);
                return found == pinnedRawCubes.end() ? -1 : found->second;
            }
            return fixture.cubeId(cube);
        });
        juce::MemoryOutputStream bytes;
        bytes.writeInt(1);
        bytes.writeInt(operation);
        bytes.writeInt(commandResult);
        const auto target = library().currentLayerTarget(fixture.group);
        bytes.writeInt64(juce::int64(target.generation));
        bytes.writeInt64(juce::int64(target.slot));
        bytes.writeInt(target.group);
        bytes.writeInt(target.layer);
        bytes.writeInt(candidateId);
        for (const auto* mesh : { displayed, owned, candidate }) {
            role(bytes, mesh);
        }
        const auto* props = library().getCurrentEnvProps(fixture.group);
        REQUIRE(props != nullptr);
        for (const int value : { int(props->active), props->scratchChan, props->mode, int(props->dynamic),
                                 int(props->tempoSync), int(props->global), int(props->logarithmic), props->scale }) {
            bytes.writeInt(value);
        }
        for (const float value : { props->gain, props->range, props->tempoScale }) {
            bytes.writeFloat(value);
        }
        bytes.writeString(fixture.input.getDefaultFolder());
        bytes.writeInt(fixture.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover));
        const auto& request = fixture.input.getEnvRasterizer()->*groupMember(ChooserRasterRequest {});
        for (const int value : { request.noiseSeed, int(request.calcDepthDimensions), int(request.cyclic),
                                 int(request.lowResCurves), int(request.overrideDimension), request.overridingDimension }) {
            bytes.writeInt(value);
        }
        bytes.writeInt64(juce::int64(catalog().counts().opens));
        bytes.writeInt64(juce::int64(catalog().counts().fileReads));
        bytes.writeInt64(juce::int64(catalog().counts().decodedMeshes));
        bytes.writeInt(int(rows.size()));
        for (const auto& row : rows) {
            bytes.writeString(row.path);
            for (const int value : { row.id, int(row.enabled), int(row.separator), int(row.category), int(row.custom) }) {
                bytes.writeInt(value);
            }
        }
        for (const int group : { LayerGroups::GroupVolume, LayerGroups::GroupPitch,
                                 LayerGroups::GroupScratch, LayerGroups::GroupTime }) {
            const auto clipboard = library().clipboardState(group);
            bytes.writeInt(int(clipboard.status));
            bytes.writeInt(library().canPasteTo(group));
            bytes.writeInt64(juce::int64(clipboard.revision));
        }
        for (const auto samples : { retained.waveX(), retained.waveY() }) {
            bytes.writeInt(samples.size());
            for (int index = 0; index < samples.size(); ++index) {
                bytes.writeFloat(samples[index]);
            }
        }
        for (const auto& work : fixture.work) {
            for (const auto value : { work.updates, work.reductions, work.restores }) {
                bytes.writeInt64(juce::int64(value));
            }
        }
        const auto& guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        bytes.writeInt64(juce::int64(guides.preparationCount()));
        bytes.writeInt64(juce::int64(guides.waveformPreparationCount()));
        const auto counts = MeshOperationDiagnostics::counts();
        for (const auto value : { counts.vertexCopies - baseline.vertexCopies,
                                  counts.ownerEntriesCopied - baseline.ownerEntriesCopied,
                                  counts.deepMeshCopies - baseline.deepMeshCopies,
                                  counts.jsonWrites - baseline.jsonWrites, counts.xmlWrites - baseline.xmlWrites }) {
            bytes.writeInt64(juce::int64(value));
        }
        // No public original counter observes voice fetches or raw detail.
        bytes.writeInt(-1);
        bytes.writeInt(-1);
        for (const auto& path : { evidenceDirectory(name, true), evidenceDirectory(name, false) }) {
            if (path.isEmpty()) {
                continue;
            }
            const auto file = juce::File(path).getChildFile(name + ".chooser.bin");
            if (path == evidenceDirectory(name, true) && file.existsAsFile()) {
                juce::MemoryBlock previous;
                REQUIRE(file.loadFileAsData(previous));
                REQUIRE(previous.getSize() == bytes.getDataSize());
                REQUIRE(std::memcmp(previous.getData(), bytes.getData(), previous.getSize()) == 0);
            } else {
                REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
            }
        }
        std::cout << "EnvelopeChooserTrace " << name << " bound=" << meshId(displayed) << " durable=" << meshId(owned)
                  << " candidate=" << meshId(candidate) << " reads=" << catalog().counts().fileReads
                  << " clipboard=" << int(library().clipboardState(fixture.group).status)
                  << " dirty=" << fixture.watch.getHaveEdited() << " voiceFetchCount=not-exposed" << '\n';
    }

    juce::File save(const juce::String& name) {
        auto action = client().captureSaveAction();
        REQUIRE(static_cast<bool>(action));
        SaveItem<EnvelopeMesh> item(&fixture.repo, "envelope", "env", &selector, std::move(action));
        item.setFolder(fixture.input.getDefaultFolder());
        juce::TextButton* button {};
        for (auto* child : item.getChildren()) {
            if (auto* label = dynamic_cast<juce::Label*>(child); label != nullptr && label->getName() == "Save editor") {
                label->setText(name, juce::dontSendNotification);
            }
            if (auto* found = dynamic_cast<juce::TextButton*>(child)) {
                button = found;
            }
        }
        REQUIRE(button != nullptr);
        item.buttonClicked(button);
        const auto path = juce::File(directories.getUserMeshDir()).getChildFile("envelope")
                .getChildFile(fixture.input.getDefaultFolder()).getChildFile(name + ".env");
        REQUIRE(path.existsAsFile());
        return path;
    }

    Fixture& fixture;
    OriginalEnvelopeSelector& selector;
    Directories& directories;
    juce::String previousContent;
    juce::File content;
    Rasterization::SnapshotView retained;
    MeshOperationDiagnostics::Counts baseline;
    int nextVertexId;
    int nextCubeId;
    int nextMeshId {};
    std::unordered_map<const EnvelopeMesh*, int> meshes;
    Rasterization::SnapshotView pinnedRaw;
    std::unordered_map<const VertCube*, int> pinnedRawCubes;
    std::vector<ChooserMenuRow> rows;
    int candidateId {};
};

}

TEST_CASE("Original Envelope chooser records actual menu preview cancel and fresh acceptance roles",
          "[cycle][envelope-chooser][original-envelope-chooser]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool active : { true, false }) {
        const int group = active ? LayerGroups::GroupVolume : LayerGroups::GroupPitch;
        CAPTURE(group, active);
        Fixture fixture(group, true);
        auto& library = fixture.repo.get<MeshLibrary>("MeshLibrary");
        library.getCurrentEnvProps(group)->active = active;
        const auto hits = fixture.hits();
        REQUIRE(!hits.empty());
        fixture.click(hits.front());
        fixture.drain();
        fixture.watch.reset();
        auto* delay = active ? &priorDelayAction(fixture) : nullptr;
        ChooserProbe probe(fixture);
        const auto prefix = juce::String("chooser-preview-g") + juce::String(group) + "-active" + juce::String(int(active));
        auto* original = probe.durable();
        const auto originalValues = chooserValues(*original);
        const auto selection = fixture.input.getSelected();
        const auto initialNoise = (fixture.input.getEnvRasterizer()->*groupMember(ChooserRasterRequest {})).noiseSeed;
        probe.capture(prefix + "-before", 0);
        probe.open();
        probe.capture(prefix + "-open", 1);
        const int first = probe.entry("brass-decay");
        const int second = probe.entry("fast-attack");
        REQUIRE(first != second);
        REQUIRE(!probe.catalog().preview(first)->sustainCubes.empty());
        REQUIRE(!probe.catalog().preview(second)->sustainCubes.empty());
        const auto reads = probe.catalog().counts().fileReads;
        const auto guideTables = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
        const auto guideWaves = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount();
        std::array<std::array<std::uint64_t, 3>, 4> canonical;
        for (std::size_t index = 0; index < canonical.size(); ++index) {
            canonical[index] = { fixture.work[index + 1].updates, fixture.work[index + 1].reductions,
                                 fixture.work[index + 1].restores };
        }
        const auto requirePreview = [&](int entry) {
            REQUIRE(probe.bound() == probe.catalog().preview(entry));
            REQUIRE(fixture.input.getCurrentMesh() == original);
            REQUIRE(probe.selector.getCurrentClientMesh() == original);
            REQUIRE(probe.durable() == original);
            REQUIRE(chooserValues(*original) == originalValues);
            REQUIRE(fixture.input.getSelected() == selection);
            REQUIRE(probe.catalog().counts().fileReads == reads);
            REQUIRE((fixture.input.getEnvRasterizer()->*groupMember(ChooserRasterRequest {})).noiseSeed == initialNoise);
            REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == guideTables);
            REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount() == guideWaves);
            for (std::size_t index = 0; index < canonical.size(); ++index) {
                REQUIRE(fixture.work[index + 1].updates == canonical[index][0]);
                REQUIRE(fixture.work[index + 1].reductions == canonical[index][1]);
                REQUIRE(fixture.work[index + 1].restores == canonical[index][2]);
            }
        };
        probe.candidateId = first;
        probe.selector.mouseOverItem(first);
        requirePreview(first);
        probe.capture(prefix + "-preview-a-sync", 2);
        fixture.drain();
        probe.capture(prefix + "-preview-a-ui", 3);
        probe.selector.mouseLeftItem(first);
        REQUIRE(probe.selector.isTimerRunning(OriginalEnvelopeSelector::RevertTimer));
        probe.capture(prefix + "-leave-a", 4);
        probe.candidateId = second;
        probe.selector.mouseOverItem(second);
        REQUIRE_FALSE(probe.selector.isTimerRunning(OriginalEnvelopeSelector::RevertTimer));
        requirePreview(second);
        probe.capture(prefix + "-rehover-b", 5);
        probe.selector.mouseLeftItem(second);
        probe.selector.timerCallback(OriginalEnvelopeSelector::RevertTimer);
        REQUIRE(fixture.input.getCurrentMesh() == original);
        REQUIRE(probe.bound() == original);
        probe.capture(prefix + "-timer-revert", 6);
        probe.candidateId = first;
        probe.selector.mouseOverItem(first);
        probe.selector.itemWasSelected(OriginalEnvelopeSelector::Cancel);
        REQUIRE(fixture.input.getCurrentMesh() == original);
        REQUIRE(probe.bound() == original);
        probe.capture(prefix + "-cancel", 7);
        probe.candidateId = second;
        probe.selector.mouseOverItem(second);
        auto* preview = probe.catalog().preview(second);
        probe.beforeTopology(true);
        probe.selector.itemWasSelected(second);
        REQUIRE(probe.durable() != original);
        REQUIRE(probe.durable() != preview);
        REQUIRE(probe.durable()->equals(*preview));
        REQUIRE(fixture.input.getCurrentMesh() == probe.durable());
        REQUIRE(probe.bound() == probe.durable());
        REQUIRE(fixture.input.getSelected().empty());
        REQUIRE(probe.catalog().counts().fileReads == reads + 1);
        REQUIRE(fixture.watch.getHaveEdited());
        probe.capture(prefix + "-accept-sync", 8);
        fixture.drain();
        probe.capture(prefix + "-accept-ui", 9);
        fixture.repo.get<Updater>("Updater").handleUpdateNowIfNeeded();
        fixture.drain();
        probe.capture(prefix + "-accept-source", 10);
        const auto accepted = chooserValues(*probe.durable());
        if (delay != nullptr) {
            fixture.watch.undo();
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            delay->handleUpdateNowIfNeeded();
            REQUIRE(chooserValues(*probe.durable()) == accepted);
            probe.capture(prefix + "-undo-delay", 11);
            fixture.watch.redo();
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            delay->handleUpdateNowIfNeeded();
            REQUIRE(chooserValues(*probe.durable()) == accepted);
            probe.capture(prefix + "-redo-delay", 12);
        } else {
            REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
        }
    }
}

TEST_CASE("Original Envelope chooser records typed Save and group-compatible clipboard roundtrips",
          "[cycle][envelope-chooser][original-envelope-chooser]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const int group : { LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch }) {
        CAPTURE(group);
        Fixture fixture(group, false);
        ChooserProbe probe(fixture);
        const auto prefix = juce::String("chooser-clipboard-cold-g") + juce::String(group);
        REQUIRE(probe.library().clipboardState(group).status == MeshLibrary::ClipboardState::Status::Empty);
        probe.capture(prefix + "-before", 0);
        probe.open();
        probe.capture(prefix + "-open", 1);
        // Use the real SaveItem callback without launching an unrelated modal
        // window. It reads the same selector client at the actual save instant.
        probe.candidateId = probe.entry("brass-decay");
        probe.selector.mouseOverItem(probe.candidateId);
        REQUIRE(probe.bound() == probe.catalog().preview(probe.candidateId));
        // Envelope's qualified client getter remains durable during hover.
        // SaveItem must serialize that actual source at either timer timing.
        const auto* saveSource = probe.selector.getCurrentClientMesh();
        REQUIRE(saveSource == probe.durable());
        const auto previewValues = chooserValues(*saveSource);
        const auto previewLoops = chooserMarkerOrdinals(*saveSource, saveSource->loopCubes);
        const auto previewSustains = chooserMarkerOrdinals(*saveSource, saveSource->sustainCubes);
        const auto previewFile = probe.save("preview-timing");
        probe.capture(prefix + "-save-preview", 13, int(previewFile.existsAsFile()));
        probe.selector.mouseLeftItem(probe.candidateId);
        probe.selector.timerCallback(OriginalEnvelopeSelector::RevertTimer);
        REQUIRE(fixture.input.getCurrentMesh() == probe.durable());
        REQUIRE(probe.bound() == probe.durable());
        const auto durableValues = chooserValues(*probe.durable());
        const auto durableTopology = chooserTopology(*probe.durable());
        const auto durableLoops = chooserMarkerOrdinals(*probe.durable(), probe.durable()->loopCubes);
        const auto durableSustains = chooserMarkerOrdinals(*probe.durable(), probe.durable()->sustainCubes);
        REQUIRE(previewValues == durableValues);
        REQUIRE(previewLoops == durableLoops);
        REQUIRE(previewSustains == durableSustains);
        probe.open();
        const auto durableFile = probe.save("durable-timing");
        probe.capture(prefix + "-save-reverted", 14, int(durableFile.existsAsFile()));
        REQUIRE_FALSE(fixture.watch.getHaveEdited());
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
        OriginalEnvelopeCatalog reloaded("env");
        reloaded.appendDirectory(previewFile.getParentDirectory());
        for (const bool preview : { true, false }) {
            const auto file = preview ? previewFile : durableFile;
            const auto found = std::find_if(reloaded.entries().begin(), reloaded.entries().end(),
                    [&](const auto& entry) { return entry.file == file; });
            REQUIRE(found != reloaded.entries().end());
            const auto* decoded = reloaded.preview(found->id);
            REQUIRE(chooserValues(*decoded) == (preview ? previewValues : durableValues));
            REQUIRE(chooserMarkerOrdinals(*decoded, decoded->loopCubes) == (preview ? previewLoops : durableLoops));
            REQUIRE(chooserMarkerOrdinals(*decoded, decoded->sustainCubes) == (preview ? previewSustains : durableSustains));
        }
        probe.open();
        const bool copied = probe.client().copyMesh(probe.library());
        REQUIRE(copied);
        REQUIRE(probe.library().canPasteTo(group));
        REQUIRE_FALSE(probe.library().canPasteTo(group == LayerGroups::GroupVolume
                ? LayerGroups::GroupPitch : LayerGroups::GroupVolume));
        probe.capture(prefix + "-copy", 15, int(copied));
        REQUIRE(probe.library().clipboardState(group).status == MeshLibrary::ClipboardState::Status::Ready);
        probe.open();
        const auto second = probe.entry("fast-attack");
        probe.candidateId = second;
        probe.beforeTopology(true);
        probe.selector.itemWasSelected(second);
        fixture.repo.get<Updater>("Updater").handleUpdateNowIfNeeded();
        fixture.drain();
        REQUIRE(chooserValues(*probe.durable()) != durableValues);
        probe.capture(prefix + "-changed-target", 16);
        fixture.watch.reset();
        probe.open();
        probe.beforeTopology(true);
        const bool pasted = probe.client().pasteMesh(probe.library());
        REQUIRE(pasted);
        REQUIRE(fixture.watch.getHaveEdited());
        probe.capture(prefix + "-paste-sync", 17, int(pasted));
        fixture.repo.get<Updater>("Updater").handleUpdateNowIfNeeded();
        fixture.drain();
        REQUIRE(chooserValues(*probe.durable()) == durableValues);
        REQUIRE(chooserTopology(*probe.durable()) == durableTopology);
        REQUIRE(chooserMarkerOrdinals(*probe.durable(), probe.durable()->loopCubes) == durableLoops);
        REQUIRE(chooserMarkerOrdinals(*probe.durable(), probe.durable()->sustainCubes) == durableSustains);
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
        probe.capture(prefix + "-paste-source", 18, int(pasted));
    }
    for (const int group : { LayerGroups::GroupVolume, LayerGroups::GroupPitch }) {
        CAPTURE(group);
        Fixture fixture(group, false);
        ChooserProbe probe(fixture);
        const auto prefix = juce::String("chooser-clipboard-warm-plain-g") + juce::String(group);
        probe.open();
        const auto originalValues = chooserValues(*probe.durable());
        const auto originalTopology = chooserTopology(*probe.durable());
        const auto originalLoops = chooserMarkerOrdinals(*probe.durable(), probe.durable()->loopCubes);
        const auto originalSustains = chooserMarkerOrdinals(*probe.durable(), probe.durable()->sustainCubes);
        probe.library().copyToClipboard(probe.library().getCurrentMesh(LayerGroups::GroupTime), LayerGroups::GroupTime);
        probe.capture(prefix + "-copy-time", 19);
        REQUIRE(probe.client().copyMesh(probe.library()));
        REQUIRE(probe.library().clipboardState(group).status == MeshLibrary::ClipboardState::Status::Ready);
        probe.capture(prefix + "-copy-envelope", 20, 1);
        probe.open();
        probe.beforeTopology(true);
        const bool pasted = probe.client().pasteMesh(probe.library());
        probe.capture(prefix + "-paste-sync", 21, int(pasted));
        fixture.repo.get<Updater>("Updater").handleUpdateNowIfNeeded();
        fixture.drain();
        // The later Envelope copy must select its typed payload even when a
        // plain Time payload still exists in the other clipboard allocation.
        REQUIRE(pasted);
        REQUIRE(chooserValues(*probe.durable()) == originalValues);
        REQUIRE(chooserTopology(*probe.durable()) == originalTopology);
        REQUIRE(chooserMarkerOrdinals(*probe.durable(), probe.durable()->loopCubes) == originalLoops);
        REQUIRE(chooserMarkerOrdinals(*probe.durable(), probe.durable()->sustainCubes) == originalSustains);
        probe.capture(prefix + "-paste-source", 22, int(pasted));
    }
}
