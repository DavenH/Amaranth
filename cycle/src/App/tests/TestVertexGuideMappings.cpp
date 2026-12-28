#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/Vertex.h>
#include <Design/Updating/Updater.h>
#include <Inter/UndoableActions.h>
#include <UI/Widgets/Knob.h>

#include "Support/CycleTestHarness.h"
#include "../CycleMeshLibraryConfig.h"
#include "../CycleTour.h"
#include "../GraphicProductsSource.h"
#include "../GuideCurveGraphicSource.h"
#include "../TimeGraphicSource.h"
#include "../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../../Inter/WaveformInter2D.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Panels/VertexPropertiesPanel.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../Updating/VisualDspUpdater.h"
#include "../../Util/CycleEnums.h"

namespace {

constexpr int group = LayerGroups::GroupTime;
constexpr std::array<int, Vertex::numElements> boxes {
    CycleTour::TargAvpBox, CycleTour::TargPhsBox, CycleTour::TargAmpBox,
    CycleTour::TargKeyBox, CycleTour::TargModBox, CycleTour::TargCrvBox
};
constexpr std::array<int, Vertex::numElements> gains {
    CycleTour::TargAvpGain, CycleTour::TargPhsGain, CycleTour::TargAmpGain,
    CycleTour::TargKeyGain, CycleTour::TargModGain, CycleTour::TargCrvGain
};
using Values = std::array<float, Vertex::numElements>;

struct Updates final : Updateable::Listener {
    void preUpdateHook(int type) override {
        updates += type == Update;
        reductions += type == ReduceDetail;
        restores += type == RestoreDetail;
    }
    int updates {};
    int reductions {};
    int restores {};
};

struct Fixture {
    explicit Fixture(bool realtime = false) {
        CycleMeshLibraryConfig::configure(library);
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
            REQUIRE(repo.get<Document>("Document").open(
                    juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
            library.setCurrentIndex(group, 0);
            library.setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
            auto& settings = repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
            settings.getGlobalSetting(AppSettings::DrawWave) = 0;
            settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
            for (int link : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
                settings.getGlobalSetting(link) = 1;
            }
            repo.get<SynthAudioSource>("SynthAudioSource").getEqualizer().parameters().setEnabled(false);
            for (auto* surface : { static_cast<Panel*>(&repo.get<Waveform3D>("Waveform3D")),
                                   static_cast<Panel*>(&repo.get<Spectrum3D>("Spectrum3D")) }) {
                REQUIRE(surface->getComponent() != nullptr);
                surface->getComponent()->setSize(64, 260);
            }
            rasterizer.setNoiseSeed(713);
            REQUIRE(GraphicProductsSource(repo).prepare(58).status == GraphicProductsSource::Status::Ready);
            REQUIRE(TimeGraphicSource(repo).prepareCrossSection().status == TimeGraphicSource::Status::Ready);
            repo.get<GuideCurvePanel>("GuideCurvePanel").rasterizeAllTables();
        }
        repo.get<Updater>("Updater").setThrottling(false, 0);
        canvas = interactor.panel->getComponent();
        interactor.panel->setComponent(nullptr);
        interactor.associateTo(interactor.panel.get(), false);
        panel.setSize(219, 211);
        panel.updateComboBoxes();
        interactor.AsyncUIUpdater::handleUpdateNowIfNeeded();
        rasterizer.addListener(&raw);
        auto& updater = repo.get<VisualDspUpdater>("VisualDspUpdater");
        updater.getTimeProcessor()->addListener(&time);
        updater.getFFTProcessor()->addListener(&spectrum);
        watcher.reset();
    }

    ~Fixture() { interactor.panel->setComponent(canvas); }

    Mesh& mesh() { return *library.getCurrentMesh(group); }
    juce::ComboBox& box(int dimension) {
        auto* result = dynamic_cast<juce::ComboBox*>(panel.getComponent(boxes[dimension]));
        REQUIRE(result != nullptr);
        return *result;
    }
    Knob& gain(int dimension) {
        auto* result = dynamic_cast<Knob*>(panel.getComponent(gains[dimension]));
        REQUIRE(result != nullptr);
        return *result;
    }
    void focus(std::initializer_list<int> indices) {
        auto& selected = interactor.getSelected();
        selected.clear();
        for (int index : indices) {
            selected.push_back(mesh().getVerts()[static_cast<std::size_t>(index)]);
        }
        interactor.setMovingVertsFromSelected();
        panel.focusGained(&interactor);
    }
    ResponsiveUndoableAction& action() {
        juce::Array<const juce::UndoableAction*> actions;
        watcher.getUndoManager().getActionsInCurrentTransaction(actions);
        REQUIRE(actions.size() == 1);
        auto* result = const_cast<ResponsiveUndoableAction*>(dynamic_cast<const ResponsiveUndoableAction*>(actions[0]));
        REQUIRE(result != nullptr);
        return *result;
    }
    void drain(ResponsiveUndoableAction& action) {
        action.handleUpdateNowIfNeeded();
        // The panel's separate async callback only grabs MainPanel keyboard
        // focus. This numeric fixture has no peer; it owns no preparation.
        panel.cancelPendingUpdate();
    }

    // Original listener subscriptions are non-removable; observers outlive the repository.
    Updates raw;
    Updates time;
    Updates spectrum;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo = harness.getRepo();
    MeshLibrary& library = repo.get<MeshLibrary>("MeshLibrary");
    WaveformInter2D& interactor = repo.get<WaveformInter2D>("WaveformInter2D");
    VertexPropertiesPanel& panel = repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
    TimeRasterizer& rasterizer = repo.get<TimeRasterizer>("TimeRasterizer");
    GuideCurveRuntime& guides = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    EditWatcher& watcher = repo.get<EditWatcher>("EditWatcher");
    juce::Component* canvas {};
};

std::vector<Values> vertexValues(const Mesh& mesh) {
    std::vector<Values> values;
    for (auto* vertex : mesh.getVerts()) {
        Values point;
        std::copy_n(vertex->values, point.size(), point.begin());
        values.push_back(point);
    }
    return values;
}

std::vector<int> mappings(const Mesh& mesh, int dimension) {
    std::vector<int> result;
    for (auto* cube : mesh.getCubes()) {
        result.push_back(cube->guideCurveAt(dimension));
    }
    return result;
}

int indexOf(const Mesh& mesh, const Vertex* vertex) {
    const auto found = std::find(mesh.getVerts().begin(), mesh.getVerts().end(), vertex);
    REQUIRE(found != mesh.getVerts().end());
    return int(found - mesh.getVerts().begin());
}

void paintEvidence(Fixture& fixture, const juce::File& directory, const juce::String& name) {
    const juce::StringArray states {
        "mapping-phase-before", "mapping-phase-redo-async", "mapping-component-redo-async",
        "gain-rt1-gesture0-release-async", "gain-guide-inapplicable-rt1"
    };
    if (!states.contains(name)) {
        return;
    }
    const auto originalBounds = fixture.panel.getBounds();
    fixture.panel.setSize(219, 211);
    juce::Image image(juce::Image::ARGB, 219, 211, true);
    juce::Graphics graphics(image);
    fixture.panel.paintEntireComponent(graphics, true);
    fixture.panel.setBounds(originalBounds);
    juce::MemoryOutputStream png;
    REQUIRE(juce::PNGImageFormat().writeImageToStream(image, png));
    REQUIRE(directory.getChildFile(name + ".png").replaceWithData(png.getData(), png.getDataSize()));
}

void evidence(Fixture& fixture, const juce::String& name) {
    auto& mesh = fixture.mesh();
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    bytes.writeInt(mesh.getNumVerts());
    for (const auto& point : vertexValues(mesh)) {
        for (float value : point) {
            bytes.writeFloat(value);
        }
    }
    bytes.writeInt(mesh.getNumCubes());
    for (auto* cube : mesh.getCubes()) {
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            bytes.writeInt(cube->guideCurveAt(dimension));
            bytes.writeFloat(cube->guideCurveGainAt(dimension));
        }
        for (auto* vertex : cube->lineVerts) {
            bytes.writeInt(indexOf(mesh, vertex));
        }
    }
    bytes.writeInt(int(fixture.interactor.getSelected().size()));
    for (auto* vertex : fixture.interactor.getSelected()) {
        bytes.writeInt(indexOf(mesh, vertex));
        bytes.writeInt(vertex->getNumOwners());
        for (auto* owner : vertex->owners) {
            const auto found = std::find(mesh.getCubes().begin(), mesh.getCubes().end(), owner);
            REQUIRE(found != mesh.getCubes().end());
            bytes.writeInt(int(found - mesh.getCubes().begin()));
        }
    }
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        bytes.writeInt(fixture.box(dimension).getSelectedId());
        bytes.writeInt(fixture.box(dimension).isEnabled());
        bytes.writeDouble(fixture.gain(dimension).getValue());
        bytes.writeInt(fixture.gain(dimension).isEnabled());
    }
    const auto prepared = TimeGraphicSource(fixture.repo).preparedCurrent();
    for (auto buffer : { prepared.snapshot.waveX(), prepared.snapshot.waveY() }) {
        bytes.writeInt(buffer.size());
        for (float value : buffer) {
            bytes.writeFloat(value);
        }
    }
    juce::DynamicObject::Ptr facts = new juce::DynamicObject();
    facts->setProperty("rawPreHook", fixture.raw.updates);
    facts->setProperty("reduce", fixture.raw.reductions);
    facts->setProperty("restore", fixture.raw.restores);
    facts->setProperty("timeStages", fixture.time.updates);
    facts->setProperty("spectrumStages", fixture.spectrum.updates);
    facts->setProperty("timeDetail", fixture.rasterizer.isDetailReduced());
    facts->setProperty("dependencyRebuilds", juce::int64(fixture.library.dependencyRebuildCount()));
    facts->setProperty("guideTables", juce::int64(fixture.guides.preparationCount()));
    facts->setProperty("guideBakes", juce::int64(fixture.guides.waveformPreparationCount()));
    facts->setProperty("canUndo", fixture.watcher.getUndoManager().canUndo());
    facts->setProperty("canRedo", fixture.watcher.getUndoManager().canRedo());
    facts->setProperty("dirty", fixture.watcher.getHaveEdited());
    facts->setProperty("focusedGroup", fixture.panel.getCurrentInteractor()->layerType);
    facts->setProperty("payloadSha256", juce::SHA256(bytes.getData(), bytes.getDataSize()).toHexString());
    const auto json = juce::JSON::toString(juce::var(facts.get()));
    std::cout << "OriginalVertexGuide name=" << name << " " << json << '\n';
    const auto root = juce::SystemStats::getEnvironmentVariable("CYCLE_VERTEX_GUIDES_EVIDENCE_DIR", {});
    if (root.isNotEmpty()) {
        const juce::File directory(root);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name + ".bin").replaceWithData(bytes.getData(), bytes.getDataSize()));
        REQUIRE(directory.getChildFile(name + ".json").replaceWithText(json));
        paintEvidence(fixture, directory, name);
    }
}

juce::MouseEvent knobPointer(Knob& knob, bool down) {
    const auto position = knob.getLocalBounds().getCentre().toFloat();
    return { juce::Desktop::getInstance().getMainMouseSource(), position,
             juce::ModifierKeys(down ? juce::ModifierKeys::leftButtonModifier : 0),
             1.f, 0.f, 0.f, 0.f, 0.f, &knob, &knob, juce::Time(1), position,
             juce::Time(1), 1, false };
}

ResponsiveUndoableAction& chooseAndReplay(Fixture& fixture, int dimension, const juce::String& name) {
    const auto before = mappings(fixture.mesh(), dimension);
    const auto vertices = vertexValues(fixture.mesh());
    auto* affected = fixture.interactor.getSelected().front()->owners.getFirst();
    REQUIRE(affected != nullptr);
    const int destination = affected->guideCurveAt(dimension) == 0 ? 1 : 0;
    REQUIRE(fixture.library.getLayerGroup(LayerGroups::GroupGuideCurve).size() > destination);
    fixture.box(dimension).setSelectedId(destination + 2, juce::sendNotificationSync);
    auto& action = fixture.action();
    REQUIRE(mappings(fixture.mesh(), dimension) == before);
    REQUIRE(vertexValues(fixture.mesh()) == vertices);
    evidence(fixture, name + "-initial-sync");
    fixture.drain(action);
    REQUIRE(mappings(fixture.mesh(), dimension) == before);
    REQUIRE(vertexValues(fixture.mesh()) == vertices);
    evidence(fixture, name + "-initial-async");
    fixture.watcher.undo();
    fixture.drain(action);
    REQUIRE(mappings(fixture.mesh(), dimension) == before);
    evidence(fixture, name + "-undo");
    fixture.watcher.redo();
    REQUIRE(affected->guideCurveAt(dimension) == destination);
    evidence(fixture, name + "-redo-sync");
    fixture.drain(action);
    evidence(fixture, name + "-redo-async");
    if (dimension != Vertex::Time) {
        REQUIRE(vertexValues(fixture.mesh()) == vertices);
    }
    return action;
}

}

TEST_CASE("Original vertex guide assignment and clear record history before the first actual mapping write",
          "[cycle][original-vertex-guides][mapping]") {
    Fixture fixture;
    fixture.focus({ 32, 33 });
    evidence(fixture, "mapping-phase-before");
    chooseAndReplay(fixture, Vertex::Phase, "mapping-phase");
    auto* cube = fixture.interactor.getSelected().front()->owners.getFirst();
    const int assigned = cube->guideCurveAt(Vertex::Phase);
    fixture.box(Vertex::Phase).setSelectedId(1, juce::sendNotificationSync);
    auto& clear = fixture.action();
    REQUIRE(cube->guideCurveAt(Vertex::Phase) == assigned);
    evidence(fixture, "mapping-clear-initial-sync");
    fixture.drain(clear);
    evidence(fixture, "mapping-clear-initial");
    fixture.watcher.undo();
    fixture.drain(clear);
    REQUIRE(cube->guideCurveAt(Vertex::Phase) == assigned);
    evidence(fixture, "mapping-clear-undo");
    fixture.watcher.redo();
    REQUIRE(cube->guideCurveAt(Vertex::Phase) == -1);
    evidence(fixture, "mapping-clear-redo-sync");
    fixture.drain(clear);
    evidence(fixture, "mapping-clear-redo");
    REQUIRE(fixture.watcher.getHaveEdited());
}

TEST_CASE("Original component guide assignment initializes real zero-Curve corners but its inverse restores mappings only",
          "[cycle][original-vertex-guides][component]") {
    Fixture fixture;
    fixture.focus({ 0, 1 });
    auto* cube = fixture.mesh().getVerts()[0]->owners.getFirst();
    REQUIRE(cube != nullptr);
    for (auto* vertex : cube->lineVerts) {
        REQUIRE(vertex->values[Vertex::Curve] == 0.f);
    }
    const int mapping = cube->guideCurveAt(Vertex::Time);
    const auto before = vertexValues(fixture.mesh());
    evidence(fixture, "mapping-component-before");
    auto& action = chooseAndReplay(fixture, Vertex::Time, "mapping-component");
    for (auto* vertex : cube->lineVerts) {
        REQUIRE(vertex->values[Vertex::Curve] == 1.f);
    }
    fixture.watcher.undo();
    fixture.drain(action);
    REQUIRE(cube->guideCurveAt(Vertex::Time) == mapping);
    for (auto* vertex : cube->lineVerts) {
        REQUIRE(vertex->values[Vertex::Curve] == 1.f);
    }
    REQUIRE(vertexValues(fixture.mesh()) != before);
    evidence(fixture, "mapping-component-inverse");
}

TEST_CASE("Original aliased first-owner guide gain retains double offsets and no-undo effect history across two gestures",
          "[cycle][original-vertex-guides][gain]") {
    for (bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(realtime);
        fixture.focus({ 32, 33 });
        chooseAndReplay(fixture, Vertex::Amp, juce::String("gain-assignment-setup-rt") + juce::String(int(realtime)));
        fixture.watcher.reset();
        fixture.panel.focusGained(&fixture.interactor);
        auto& gain = fixture.gain(Vertex::Amp);
        auto* cube = fixture.mesh().getVerts()[32]->owners.getFirst();
        REQUIRE(cube == fixture.mesh().getVerts()[33]->owners.getFirst());
        const auto vertices = vertexValues(fixture.mesh());
        auto& delay = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
        auto* feedback = delay.getKnob<juce::Slider>(CycDelay::Feedback);
        REQUIRE(feedback != nullptr);
        const auto originalDelay = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay()
                .parameters().commandValue(CycDelay::Feedback);
        const double editedDelay = originalDelay == 0.73 ? 0.21 : 0.73;
        delay.sliderDragStarted(feedback);
        feedback->setValue(editedDelay, juce::dontSendNotification);
        delay.sliderValueChanged(feedback);
        delay.sliderDragEnded(feedback);
        delay.handleUpdateNowIfNeeded();
        auto& prior = fixture.action();
        prior.handleUpdateNowIfNeeded();
        float baseline = float(gain.getValue());
        const auto diagnostics = MeshOperationDiagnostics::counts();
        for (int gesture = 0; gesture < 2; ++gesture) {
            const auto name = juce::String("gain-rt") + juce::String(int(realtime)) + "-gesture" + juce::String(gesture);
            evidence(fixture, name + "-before");
            gain.mouseDown(knobPointer(gain, true));
            evidence(fixture, name + "-down-sync");
            fixture.interactor.AsyncUIUpdater::handleUpdateNowIfNeeded();
            evidence(fixture, name + "-down-async");
            int update {};
            for (double requested : { 0.9123456789, gesture == 0 ? 0.7312345678 : 0.6123456789 }) {
                float expected = cube->guideCurveGainAt(Vertex::Amp);
                for (auto* selected : fixture.interactor.getSelected()) {
                    REQUIRE(selected->owners.getFirst() == cube);
                    expected = juce::jlimit(0.f, 1.f, float(double(expected) + (requested - baseline)));
                }
                gain.setValue(requested, juce::sendNotificationSync);
                REQUIRE(cube->guideCurveGainAt(Vertex::Amp) == expected);
                baseline = float(requested);
                const auto phase = name + "-value" + juce::String(++update);
                evidence(fixture, phase + "-sync");
                fixture.interactor.AsyncUIUpdater::handleUpdateNowIfNeeded();
                evidence(fixture, phase + "-async");
            }
            gain.mouseUp(knobPointer(gain, false));
            evidence(fixture, name + "-release-sync");
            fixture.interactor.AsyncUIUpdater::handleUpdateNowIfNeeded();
            evidence(fixture, name + "-release-async");
            REQUIRE(&fixture.action() == &prior);
            REQUIRE(vertexValues(fixture.mesh()) == vertices);
        }
        fixture.watcher.undo();
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        prior.handleUpdateNowIfNeeded();
        REQUIRE(fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay().parameters()
                .commandValue(CycDelay::Feedback) == originalDelay);
        REQUIRE_FALSE(fixture.watcher.getHaveEdited());
        evidence(fixture, juce::String("gain-prior-undo-rt") + juce::String(int(realtime)));
        fixture.watcher.redo();
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        prior.handleUpdateNowIfNeeded();
        REQUIRE(fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay().parameters()
                .commandValue(CycDelay::Feedback) == editedDelay);
        fixture.box(Vertex::Amp).setSelectedId(1, juce::sendNotificationSync);
        auto& clear = fixture.action();
        fixture.drain(clear);
        fixture.watcher.undo();
        fixture.drain(clear);
        fixture.watcher.redo();
        fixture.drain(clear);
        fixture.panel.focusGained(&fixture.interactor);
        REQUIRE(fixture.box(Vertex::Amp).getSelectedId() == 1);
        const float unchanged = cube->guideCurveGainAt(Vertex::Amp);
        const int raw = fixture.raw.updates;
        const int stages = fixture.time.updates;
        gain.mouseDown(knobPointer(gain, true));
        gain.setValue(0.22, juce::sendNotificationSync);
        gain.setValue(0.44, juce::sendNotificationSync);
        gain.mouseUp(knobPointer(gain, false));
        fixture.interactor.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(cube->guideCurveGainAt(Vertex::Amp) == unchanged);
        REQUIRE(fixture.raw.updates == raw);
        REQUIRE(fixture.time.updates == stages);
        evidence(fixture, juce::String("gain-null-rt") + juce::String(int(realtime)));
        auto& guide = fixture.repo.get<GuideCurvePanel>("GuideCurvePanel");
        guide.getSelected() = { guide.getMesh()->getVerts().front() };
        guide.setMovingVertsFromSelected();
        fixture.panel.focusGained(&guide);
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            REQUIRE_FALSE(fixture.box(dimension).isEnabled());
            REQUIRE_FALSE(fixture.gain(dimension).isEnabled());
        }
        evidence(fixture, juce::String("gain-guide-inapplicable-rt") + juce::String(int(realtime)));
        const auto after = MeshOperationDiagnostics::counts();
        REQUIRE(after.deepMeshCopies == diagnostics.deepMeshCopies);
        REQUIRE(after.xmlWrites == diagnostics.xmlWrites);
        REQUIRE(after.jsonWrites == diagnostics.jsonWrites);
    }
}
