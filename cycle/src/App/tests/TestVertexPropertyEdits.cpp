#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <limits>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/GuideCurveResources.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/Vertex.h>
#include <Curve/Mesh/VertCube.h>
#include <Obj/MorphPosition.h>
#include <Design/Updating/Updater.h>
#include <Inter/UndoableActions.h>
#include <UI/Panels/Panel.h>

#include "Support/CycleTestHarness.h"
#include "../CycleTour.h"
#include "../CycleMeshLibraryConfig.h"
#include "../GraphicProductsSource.h"
#include "../GuideCurveGraphicSource.h"
#include "../TimeGraphicSource.h"
#include "../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../../Inter/WaveformInter2D.h"
#include "../../UI/Panels/VertexPropertiesPanel.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/Widgets/HSlider.h"
#include "../../Updating/VisualDspUpdater.h"
#include "../../Util/CycleEnums.h"

using CycleTestSupport::CycleTestHarness;
using CycleTestSupport::ScopedPresetLoadSuppression;

namespace {
    struct VertexSnapshot {
        Vertex* vertex;
        std::array<float, Vertex::numElements> values;
        juce::Array<VertCube*> owners;
    };

    using MeshSnapshot = std::vector<VertexSnapshot>;
    constexpr size_t valueBytes = sizeof(float) * Vertex::numElements;

    MeshSnapshot snapshotMesh(const Mesh& mesh) {
        MeshSnapshot result;
        for (auto* vertex : mesh.getVerts()) {
            VertexSnapshot snapshot { vertex, {}, vertex->owners };
            std::memcpy(snapshot.values.data(), vertex->values, valueBytes);
            result.push_back(snapshot);
        }
        return result;
    }

    void requireMesh(const Mesh& mesh, const MeshSnapshot& expected) {
        REQUIRE(mesh.getVerts().size() == expected.size());
        for (size_t index = 0; index < expected.size(); ++index) {
            CAPTURE(index);
            const auto* vertex = mesh.getVerts()[index];
            REQUIRE(vertex == expected[index].vertex);
            REQUIRE(vertex->owners == expected[index].owners);
            REQUIRE(std::memcmp(vertex->values, expected[index].values.data(), valueBytes) == 0);
        }
    }

    void setTimePoleValues(VertCube& cube, int dimension, float low, float high) {
        for (int index = 0; index < (int) VertCube::numVerts; ++index) {
            bool time;
            bool red;
            bool blue;
            VertCube::getPoles(index, time, red, blue);
            cube.getVertex(index)->values[dimension] = time ? high : low;
        }
    }

    VertCube* addPhaseLine(Mesh& mesh, float low, float high) {
        auto* cube = new VertCube(&mesh);
        cube->initVerts(MorphPosition(0.f, 0.f, 0.f));
        setTimePoleValues(*cube, Vertex::Phase, low, high);
        mesh.addCube(cube);
        return cube;
    }

    constexpr std::array<int, Vertex::numElements> scalarTargets {
        CycleTour::TargTimeSlider, CycleTour::TargPhsSlider, CycleTour::TargAmpSlider,
        CycleTour::TargKeySlider, CycleTour::TargMorphSlider, CycleTour::TargCrvSlider
    };

    // Frozen original inspector summary; do not use the extracted core as the UI oracle.
    std::array<float, Vertex::numElements> originalSliderValues(const std::vector<Vertex*>& selected, bool wrapsPhase) {
        std::array<float, Vertex::numElements> values {};
        if (selected.empty()) {
            return values;
        }
        const float inverseSize = 1 / float(selected.size());
        for (auto* vertex : selected) {
            for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                float value = vertex->values[dimension];
                if (dimension == Vertex::Phase && wrapsPhase && value > 1) {
                    value -= 1;
                }
                values[dimension] += value * inverseSize;
            }
        }
        return values;
    }

    void originalSliderOffset(
            MeshSnapshot& expected,
            const std::vector<VertexFrame>& targets,
            int dimension,
            double requested,
            float previous,
            juce::Range<float> limits) {
        for (const auto& frame : targets) {
            const auto target = std::find_if(expected.begin(), expected.end(), [&frame](const VertexSnapshot& value) {
                return value.vertex == frame.vert;
            });
            REQUIRE(target != expected.end());
            float& value = target->values[dimension];
            value += requested - previous;
            value = juce::jlimit(limits.getStart(), limits.getEnd(), value);
        }
    }

    struct Updates final : Updateable::Listener {
        void preUpdateHook(int type) override {
            if (type == Update) {
                ++updates;
            } else if (type == ReduceDetail) {
                ++reductions;
            } else if (type == RestoreDetail) {
                ++restores;
            }
        }
        std::size_t updates {};
        std::size_t reductions {};
        std::size_t restores {};
    };

    struct Fixture {
        explicit Fixture(bool saved = false, bool realtime = false) {
            REQUIRE(mesh != nullptr);
            setLinked(true);
            interactor.getCollisionDetector().setEnabled(true);
            if (saved) {
                prepareSavedScene();
            } else {
                REQUIRE(mesh->getNumVerts() == 0);
                REQUIRE(mesh->getNumCubes() == 0);
                addPhaseLine(*mesh, 0.25f, 0.75f);
                moving = addPhaseLine(*mesh, 0.85f, 1.95f);
                repo.get<TimeRasterizer>("TimeRasterizer").updateGeometry(mesh);
            }
            repo.get<Settings>("Settings").getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;

            // This harness has no GL peer; selection refresh must use the no-display lifecycle.
            canvasComponent = interactor.panel->getComponent();
            REQUIRE(canvasComponent != nullptr);
            interactor.panel->setComponent(nullptr);
            interactor.associateTo(interactor.panel.get(), false);
            if (saved) {
                auto& guide = repo.get<GuideCurvePanel>("GuideCurvePanel");
                guideComponent = guide.Panel::getComponent();
                REQUIRE(guideComponent != nullptr);
                guide.Panel::setComponent(nullptr);
                guide.associateTo(&guide, false);
                suppression.reset();
                repo.get<Updater>("Updater").setThrottling(false, 0);
                repo.get<TimeRasterizer>("TimeRasterizer").addListener(&rawTime);
                repo.get<GuideCurveGraphicSource>("GuideCurveGraphicSource").rasterizer().addListener(&rawGuide);
                repo.get<VisualDspUpdater>("VisualDspUpdater").getTimeProcessor()->addListener(&timeStages);
                repo.get<EditWatcher>("EditWatcher").reset();
            }
        }

        ~Fixture() {
            interactor.panel->setComponent(canvasComponent);
            if (guideComponent != nullptr) {
                repo.get<GuideCurvePanel>("GuideCurvePanel").Panel::setComponent(guideComponent);
            }
        }

        void prepareSavedScene() {
            auto& library = repo.get<MeshLibrary>("MeshLibrary");
            CycleMeshLibraryConfig::configure(library);
            REQUIRE(repo.get<Document>("Document").open(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
            library.setCurrentIndex(LayerGroups::GroupTime, 0);
            library.setCurrentIndex(LayerGroups::GroupGuideCurve, 0);
            mesh = interactor.getMesh();
            auto& settings = repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::DrawWave) = 0;
            settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
            repo.get<SynthAudioSource>("SynthAudioSource").getEqualizer().parameters().setEnabled(false);
            for (auto* surface : { static_cast<Panel*>(&repo.get<Waveform3D>("Waveform3D")),
                                   static_cast<Panel*>(&repo.get<Spectrum3D>("Spectrum3D")) }) {
                REQUIRE(surface->getComponent() != nullptr);
                surface->getComponent()->setSize(64, 260);
            }
            repo.get<TimeRasterizer>("TimeRasterizer").setNoiseSeed(713);
            GraphicProductsSource products(repo);
            REQUIRE(products.prepare(58).status == GraphicProductsSource::Status::Ready);
            REQUIRE(TimeGraphicSource(repo).prepareCrossSection().status == TimeGraphicSource::Status::Ready);
            repo.get<GuideCurvePanel>("GuideCurvePanel").layerChanged();
            repo.get<GuideCurvePanel>("GuideCurvePanel").rasterizeAllTables();
        }

        void setLinked(bool linked) {
            auto& settings = repo.get<Settings>("Settings");
            for (const int setting : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
                settings.getGlobalSetting(setting) = linked ? 1 : 0;
            }
        }

        juce::Slider& focusSelection(int target, const std::vector<Vertex*>& selected) {
            return focusSelection(interactor, target, selected);
        }

        juce::Slider& focusSelection(Interactor& caller, int target, const std::vector<Vertex*>& selected) {
            caller.getSelected() = selected;
            caller.setMovingVertsFromSelected();
            panel.focusGained(&caller);
            auto* slider = dynamic_cast<juce::Slider*>(panel.getComponent(target));
            REQUIRE(slider != nullptr);
            REQUIRE(slider->isEnabled());
            return *slider;
        }

        bool validSelection() {
            auto& detector = interactor.getCollisionDetector();
            detector.setCurrentSelection(mesh, interactor.getSelectedMovingVerts());
            return detector.validate();
        }

        // Observers outlive the original repository's non-removable listeners.
        Updates rawTime;
        Updates rawGuide;
        Updates timeStages;
        CycleTestHarness harness;
        SingletonRepo& repo = harness.getRepo();
        std::unique_ptr<ScopedPresetLoadSuppression> suppression = std::make_unique<ScopedPresetLoadSuppression>(repo);
        WaveformInter2D& interactor = repo.get<WaveformInter2D>("WaveformInter2D");
        VertexPropertiesPanel& panel = repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
        Mesh* mesh = interactor.getMesh();
        VertCube* moving {};
        juce::Component* canvasComponent {};
        juce::Component* guideComponent {};
    };
}

TEST_CASE("Vertex property phase collisions restore expanded and aliased targets exactly",
          "[cycle][vertex-property-edits][integration][ui][collision][rollback]") {
    for (const int selections : { 1, 2 }) {
        DYNAMIC_SECTION("selected corners=" << selections) {
            Fixture fixture;
            std::vector<Vertex*> selected { fixture.moving->getVertex(VertCube::y1r0b0) };
            if (selections == 2) {
                selected.push_back(fixture.moving->getVertex(VertCube::y0r0b0));
            }
            auto& slider = fixture.focusSelection(CycleTour::TargPhsSlider, selected);
            const auto& targets = fixture.interactor.getSelectedMovingVerts();
            REQUIRE(targets.size() == VertCube::numVerts * selections);
            for (auto* vertex : fixture.moving->toArray()) {
                const auto occurrences = std::count_if(targets.begin(), targets.end(), [vertex](const VertexFrame& frame) {
                    return frame.vert == vertex;
                });
                REQUIRE(occurrences == selections);
            }
            REQUIRE(fixture.interactor.rasterizerWrapsVertices());
            REQUIRE(fixture.interactor.vertexLimits[Vertex::Phase].getEnd() == 1.9999f);
            REQUIRE(fixture.validSelection());
            const auto before = snapshotMesh(*fixture.mesh);

            // The rejected move clamps the low pole to zero while the high pole remains above one.
            setTimePoleValues(*fixture.moving, Vertex::Phase, 0.f, 1.05f);
            REQUIRE_FALSE(fixture.validSelection());
            setTimePoleValues(*fixture.moving, Vertex::Phase, 0.85f, 1.95f);
            requireMesh(*fixture.mesh, before);

            const double baseline = slider.getValue();
            const double rejected = baseline - 0.9 / selections;
            REQUIRE(rejected > slider.getMinimum());
            slider.setValue(rejected, juce::sendNotificationSync);
            requireMesh(*fixture.mesh, before);
            REQUIRE(slider.getValue() == baseline);
            REQUIRE(fixture.interactor.getSelected() == selected);
            REQUIRE(fixture.validSelection());

            // A subsequent valid move must use the unchanged baseline and contextual phase limits.
            const double accepted = baseline + 0.015625;
            slider.setValue(accepted, juce::sendNotificationSync);
            auto expected = before;
            for (auto& vertex : expected) {
                if (vertex.vertex->isOwnedBy(fixture.moving)) {
                    vertex.values[Vertex::Phase] += selections * 0.015625f;
                }
            }
            requireMesh(*fixture.mesh, expected);
            REQUIRE(slider.getValue() == accepted);
            REQUIRE(fixture.validSelection());

            const double continuation = accepted + 0.006123456789;
            originalSliderOffset(expected, targets, Vertex::Phase, continuation, (float) accepted,
                                 fixture.interactor.vertexLimits[Vertex::Phase]);
            slider.setValue(continuation, juce::sendNotificationSync);
            requireMesh(*fixture.mesh, expected);
            REQUIRE(slider.getValue() == continuation);
            REQUIRE(fixture.validSelection());

            const float previous = (float) continuation;
            REQUIRE((double) previous != continuation);
            slider.setValue(previous - 0.9 / selections, juce::sendNotificationSync);
            requireMesh(*fixture.mesh, expected);
            REQUIRE(slider.getValue() == (double) previous);
            REQUIRE(fixture.validSelection());

            const double resumed = previous + 0.00123456789;
            originalSliderOffset(expected, targets, Vertex::Phase, resumed, previous,
                                 fixture.interactor.vertexLimits[Vertex::Phase]);
            slider.setValue(resumed, juce::sendNotificationSync);
            requireMesh(*fixture.mesh, expected);
            REQUIRE(slider.getValue() == resumed);
            REQUIRE(fixture.interactor.getSelected() == selected);
            REQUIRE(fixture.validSelection());
        }
    }
}

TEST_CASE("Vertex property amplitude callbacks preserve finite slider precision and clamping",
          "[cycle][vertex-property-edits][integration][ui][legacy-parity]") {
    Fixture fixture;
    setTimePoleValues(*fixture.moving, Vertex::Amp, 0.1f, 0.93f);
    auto& slider = fixture.focusSelection(
            CycleTour::TargAmpSlider, { fixture.moving->getVertex(VertCube::y0r0b0) });
    REQUIRE(fixture.interactor.getSelectedMovingVerts().size() == VertCube::numVerts);
    REQUIRE(fixture.validSelection());
    auto expected = snapshotMesh(*fixture.mesh);
    float previousValue = (float) slider.getValue();
    float low = 0.1f;
    float high = 0.93f;
    const double firstRequest = previousValue + 0.123456789;

    for (const double requested : { firstRequest, 0.073456789 }) {
        CAPTURE(requested);
        // Legacy arithmetic stores the double-valued addition in float before constraining it.
        low += requested - previousValue;
        high += requested - previousValue;
        low = juce::jlimit(0.f, 1.f, low);
        high = juce::jlimit(0.f, 1.f, high);
        slider.setValue(requested, juce::sendNotificationSync);
        for (auto& vertex : expected) {
            if (vertex.vertex->isOwnedBy(fixture.moving)) {
                vertex.values[Vertex::Amp] = vertex.values[Vertex::Time] == 0.f ? low : high;
            }
        }
        requireMesh(*fixture.mesh, expected);
        REQUIRE(slider.getValue() == requested);
        REQUIRE(fixture.validSelection());
        previousValue = (float) requested;
    }
}

TEST_CASE("Vertex property invalid second targets roll back the applied prefix and slider baseline",
          "[cycle][vertex-property-edits][integration][ui][validation][rollback]") {
    const float infinity = std::numeric_limits<float>::infinity();
    for (const float invalid : { std::numeric_limits<float>::quiet_NaN(), infinity, -infinity }) {
        DYNAMIC_SECTION("second amplitude=" << invalid) {
            Fixture fixture;
            fixture.setLinked(false);
            auto* first = fixture.moving->getVertex(VertCube::y0r0b0);
            auto* second = fixture.moving->getVertex(VertCube::y0r0b1);
            first->values[Vertex::Amp] = 0.937f;
            second->values[Vertex::Amp] = 0.137f;
            const std::vector<Vertex*> selected { first, second };
            auto& slider = fixture.focusSelection(CycleTour::TargAmpSlider, selected);
            const auto& targets = fixture.interactor.getSelectedMovingVerts();
            REQUIRE(targets.size() == 2);
            REQUIRE(targets[0].vert == first);
            REQUIRE(targets[1].vert == second);
            auto expected = snapshotMesh(*fixture.mesh);
            const double baseline = slider.getValue();
            const double requested = baseline + 0.45;
            REQUIRE(requested < slider.getMaximum());

            // Establish the finite UI baseline before corrupting the second selected target.
            second->values[Vertex::Amp] = invalid;
            const auto invalidState = snapshotMesh(*fixture.mesh);
            slider.setValue(requested, juce::sendNotificationSync);
            requireMesh(*fixture.mesh, invalidState);
            REQUIRE(slider.getValue() == baseline);
            REQUIRE(fixture.interactor.getSelected() == selected);

            second->values[Vertex::Amp] = 0.137f;
            slider.setValue(requested, juce::sendNotificationSync);
            for (auto& vertex : expected) {
                if (vertex.vertex == first) {
                    vertex.values[Vertex::Amp] = 1.f;
                } else if (vertex.vertex == second) {
                    vertex.values[Vertex::Amp] += requested - baseline;
                }
            }
            requireMesh(*fixture.mesh, expected);
            REQUIRE(slider.getValue() == requested);
            REQUIRE(fixture.validSelection());
        }
    }
}

TEST_CASE("Original vertex sliders show the exact selected summaries cyclic phases and applicability",
          "[cycle][vertex-property-edits][integration][ui][summary][legacy-parity]") {
    Fixture fixture;
    auto* low = fixture.moving->lineVerts[0];
    auto* high = fixture.moving->lineVerts[4];
    const std::vector<Vertex*> selections[] { {}, { high }, { high, low }, { high, low, high } };
    for (const float phase : { 1.f, 1.0000001f, 1.9999f }) {
        high->values[Vertex::Phase] = phase;
        for (const int mask : { 0, 45, 63 }) {
            for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                fixture.interactor.vertexProps.sliderApplicable[dimension] = (mask & (1 << dimension)) != 0;
            }
            for (const auto& selected : selections) {
                CAPTURE(phase, mask, selected.size());
                fixture.interactor.getSelected() = selected;
                fixture.interactor.setMovingVertsFromSelected();
                const auto before = snapshotMesh(*fixture.mesh);
                fixture.panel.focusGained(&fixture.interactor);
                const auto expected = originalSliderValues(selected, fixture.interactor.rasterizerWrapsVertices());
                for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                    auto* slider = dynamic_cast<juce::Slider*>(fixture.panel.getComponent(scalarTargets[dimension]));
                    REQUIRE(slider != nullptr);
                    REQUIRE(slider->isEnabled() == ((mask & (1 << dimension)) != 0));
                    REQUIRE(slider->getValue() == juce::jlimit(0.0, 1.0, (double) expected[dimension]));
                }
                requireMesh(*fixture.mesh, before);
            }
        }
    }
}

TEST_CASE("Original six vertex slider callbacks preserve ordered linked offsets clamps and float baselines",
          "[cycle][vertex-property-edits][integration][ui][legacy-parity][links]") {
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        Fixture fixture;
        fixture.interactor.getCollisionDetector().setEnabled(false);
        const std::vector<Vertex*> selected { fixture.moving->lineVerts[0], fixture.moving->lineVerts[4] };
        auto& slider = fixture.focusSelection(scalarTargets[dimension], selected);
        const auto& targets = fixture.interactor.getSelectedMovingVerts();
        REQUIRE(targets.size() == 2 * VertCube::numVerts);
        float previous = originalSliderValues(selected, fixture.interactor.rasterizerWrapsVertices())[dimension];
        auto expected = snapshotMesh(*fixture.mesh);
        for (const double requested : { 0.73123456789, 0.073456789, 1.0, 0.0 }) {
            CAPTURE(dimension, requested, previous);
            originalSliderOffset(expected, targets, dimension, requested, previous, fixture.interactor.vertexLimits[dimension]);
            slider.setValue(requested, juce::sendNotificationSync);
            requireMesh(*fixture.mesh, expected);
            REQUIRE(slider.getValue() == requested);
            REQUIRE(fixture.interactor.getSelected() == selected);
            previous = (float) requested;
        }
    }
}

TEST_CASE("Original disabled vertex slider callbacks preserve the baseline for later enabled edits",
          "[cycle][vertex-property-edits][integration][ui][applicability]") {
    Fixture fixture;
    fixture.setLinked(false);
    auto* vertex = fixture.moving->lineVerts[0];
    auto& slider = fixture.focusSelection(CycleTour::TargAmpSlider, { vertex });
    const float previous = (float) slider.getValue();
    const auto before = snapshotMesh(*fixture.mesh);
    fixture.interactor.vertexProps.sliderApplicable[Vertex::Amp] = false;
    fixture.panel.updateSliderProperties();
    REQUIRE_FALSE(slider.isEnabled());
    slider.setValue(0.7, juce::sendNotificationSync);
    requireMesh(*fixture.mesh, before);
    REQUIRE(slider.getValue() == 0.7);

    fixture.interactor.vertexProps.sliderApplicable[Vertex::Amp] = true;
    fixture.panel.updateSliderProperties();
    REQUIRE(slider.isEnabled());
    auto expected = before;
    originalSliderOffset(expected, fixture.interactor.getSelectedMovingVerts(), Vertex::Amp, 0.3, previous,
                         fixture.interactor.vertexLimits[Vertex::Amp]);
    slider.setValue(0.3, juce::sendNotificationSync);
    requireMesh(*fixture.mesh, expected);
    REQUIRE(slider.getValue() == 0.3);
}

namespace {

int vertexIndex(const Mesh& mesh, Vertex* vertex) {
    const auto found = std::find(mesh.getVerts().begin(), mesh.getVerts().end(), vertex);
    REQUIRE(found != mesh.getVerts().end());
    return static_cast<int>(found - mesh.getVerts().begin());
}

void scalarPanelImage(Fixture& fixture, const juce::File& folder, const juce::String& name) {
    if (!name.endsWith("-before") && !name.endsWith("-release-ui")) {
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
    REQUIRE(folder.getChildFile(name + ".png").replaceWithData(png.getData(), png.getDataSize()));
}

void scalarEvidence(Fixture& fixture, Interactor& caller, Mesh& mesh, int dimension,
                    float acceptedBaseline, const juce::String& name) {
    const bool guide = caller.layerType == LayerGroups::GroupGuideCurve;
    auto& graphics = fixture.repo.get<GuideCurveGraphicSource>("GuideCurveGraphicSource");
    auto& runtime = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    const auto prepared = guide ? graphics.preparedCurrent().snapshot : TimeGraphicSource(fixture.repo).preparedCurrent().snapshot;
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    bytes.writeInt(caller.layerType);
    bytes.writeInt(dimension);
    bytes.writeFloat(acceptedBaseline);
    bytes.writeInt(mesh.getNumVerts());
    for (auto* vertex : mesh.getVerts()) {
        for (float value : vertex->values) {
            bytes.writeFloat(value);
        }
    }
    bytes.writeInt(static_cast<int>(caller.getSelected().size()));
    for (auto* vertex : caller.getSelected()) {
        bytes.writeInt(vertexIndex(mesh, vertex));
    }
    bytes.writeInt(static_cast<int>(caller.getSelectedMovingVerts().size()));
    for (const auto& frame : caller.getSelectedMovingVerts()) {
        bytes.writeInt(vertexIndex(mesh, frame.vert));
    }
    for (int target : scalarTargets) {
        auto* slider = dynamic_cast<juce::Slider*>(fixture.panel.getComponent(target));
        REQUIRE(slider != nullptr);
        bytes.writeDouble(slider->getValue());
        bytes.writeInt(slider->isEnabled() ? 1 : 0);
    }
    for (auto values : { prepared.waveX(), prepared.waveY() }) {
        bytes.writeInt(values.size());
        for (int index = 0; index < values.size(); ++index) {
            bytes.writeFloat(values[index]);
        }
    }
    bool rawMatches = true;
    bool tableMatches = true;
    std::vector<float> table;
    if (guide) {
        FXRasterizer original(nullptr, "OriginalInspectorFx");
        original.setMesh(&mesh);
        original.performUpdate(Update);
        const auto expected = original.snapshotView();
        rawMatches = prepared.waveY().size() == expected.waveY().size()
                && std::memcmp(prepared.waveY().get(), expected.waveY().get(), expected.waveY().size() * sizeof(float)) == 0;
        const int channel = fixture.repo.get<MeshLibrary>("MeshLibrary").getCurrentIndex(LayerGroups::GroupGuideCurve);
        GuideCurveResources oracle;
        oracle.ensureCount(runtime.size());
        oracle.setBuffers();
        oracle.parameters(channel) = runtime.parameters(channel);
        oracle.prepareTable(channel, &mesh, GuideCurveResources::Preparation::Single);
        const GuideCurveProvider::ScopedAccess access(&runtime);
        const auto actual = runtime.getTable(channel);
        const auto wanted = oracle.getTable(channel);
        table.assign(actual.get(), actual.get() + actual.size());
        tableMatches = actual.size() == wanted.size()
                && std::memcmp(actual.get(), wanted.get(), wanted.size() * sizeof(float)) == 0;
    }
    bytes.writeInt(static_cast<int>(table.size()));
    for (float value : table) {
        bytes.writeFloat(value);
    }
    const bool timeDetail = fixture.repo.get<TimeRasterizer>("TimeRasterizer").isDetailReduced();
    bytes.writeInt(timeDetail ? 1 : 0);
    const auto work = graphics.counts();
    const auto copies = MeshOperationDiagnostics::counts();
    std::cout << "OriginalVertexScalar name=" << name << " group=" << caller.layerType << " dimension=" << dimension
              << " baseline=" << acceptedBaseline << " logical=" << caller.getSelected().size()
              << " expanded=" << caller.getSelectedMovingVerts().size()
              << " rawTimePreHook=" << fixture.rawTime.updates << " guidePreHook=" << fixture.rawGuide.updates
              << " timeStages=" << fixture.timeStages.updates << " timeReduced=" << timeDetail
              << " reduce=" << (guide ? fixture.rawGuide.reductions : fixture.rawTime.reductions)
              << " restore=" << (guide ? fixture.rawGuide.restores : fixture.rawTime.restores)
              << " authored=" << work.authoredUpdates << " single=" << work.singleTables
              << " fills=" << runtime.preparationCount() << " bakes=" << runtime.waveformPreparationCount()
              << " rawMatches=" << rawMatches << " tableMatches=" << tableMatches
              << " modified=" << fixture.repo.get<EditWatcher>("EditWatcher").getHaveEdited()
              << " meshCopies=" << copies.deepMeshCopies
              << " sha256=" << juce::SHA256(bytes.getData(), bytes.getDataSize()).toHexString() << '\n';
    const auto directory = juce::SystemStats::getEnvironmentVariable("CYCLE_VERTEX_PROPERTIES_EVIDENCE_DIR", {});
    if (directory.isNotEmpty()) {
        const juce::File folder(directory);
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(folder.getChildFile(name + ".bin").replaceWithData(bytes.getData(), bytes.getDataSize()));
        scalarPanelImage(fixture, folder, name);
    }
}

MeshSnapshot scalarTwice(Fixture& fixture, Interactor& caller, Mesh& mesh, juce::Slider& slider,
                        int dimension, const std::array<double, 2>& requests, const juce::String& name) {
    auto expected = snapshotMesh(mesh);
    float baseline = static_cast<float>(slider.getValue());
    auto& watcher = fixture.repo.get<EditWatcher>("EditWatcher");
    juce::Array<const juce::UndoableAction*> prior;
    watcher.getUndoManager().getActionsInCurrentTransaction(prior);
    const bool dirty = watcher.getHaveEdited();
    const auto copies = MeshOperationDiagnostics::counts();
    scalarEvidence(fixture, caller, mesh, dimension, baseline, name + "-before");
    fixture.panel.sliderDragStarted(&slider);
    scalarEvidence(fixture, caller, mesh, dimension, baseline, name + "-down-sync");
    caller.AsyncUIUpdater::handleUpdateNowIfNeeded();
    scalarEvidence(fixture, caller, mesh, dimension, baseline, name + "-down-ui");
    int update {};
    for (double requested : requests) {
        originalSliderOffset(expected, caller.getSelectedMovingVerts(), dimension, requested, baseline,
                caller.vertexLimits[dimension]);
        slider.setValue(requested, juce::sendNotificationSync);
        requireMesh(mesh, expected);
        REQUIRE(slider.getValue() == requested);
        baseline = static_cast<float>(requested);
        scalarEvidence(fixture, caller, mesh, dimension, baseline, name + "-value" + juce::String(++update) + "-sync");
        caller.AsyncUIUpdater::handleUpdateNowIfNeeded();
        scalarEvidence(fixture, caller, mesh, dimension, baseline, name + "-value" + juce::String(update) + "-ui");
    }
    fixture.panel.sliderDragEnded(&slider);
    scalarEvidence(fixture, caller, mesh, dimension, baseline, name + "-release-sync");
    caller.AsyncUIUpdater::handleUpdateNowIfNeeded();
    scalarEvidence(fixture, caller, mesh, dimension, baseline, name + "-release-ui");
    juce::Array<const juce::UndoableAction*> after;
    watcher.getUndoManager().getActionsInCurrentTransaction(after);
    REQUIRE(after == prior);
    REQUIRE(watcher.getHaveEdited() == dirty);
    const auto afterCopies = MeshOperationDiagnostics::counts();
    REQUIRE(afterCopies.deepMeshCopies == copies.deepMeshCopies);
    REQUIRE(afterCopies.jsonWrites == copies.jsonWrites);
    REQUIRE(afterCopies.xmlWrites == copies.xmlWrites);
    requireMesh(mesh, expected);
    return expected;
}

}

TEST_CASE("Original saved Time scalar inspector retains aliased relative baselines through two updates and release",
          "[cycle][vertex-property-edits][original-vertex-scalars]") {
    for (bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(true, realtime);
        REQUIRE(fixture.mesh->getNumVerts() == 40);
        auto& slider = fixture.focusSelection(CycleTour::TargAmpSlider,
                { fixture.mesh->getVerts()[32], fixture.mesh->getVerts()[33] });
        REQUIRE(fixture.interactor.getSelectedMovingVerts().size() == 16);
        const auto name = juce::String("scalar-time-aliased-amp-rt") + juce::String(int(realtime));
        scalarTwice(fixture, fixture.interactor, *fixture.mesh, slider, Vertex::Amp, { 0.98, 0.8123456789 }, name);
        REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getUndoManager().canUndo());
    }
}

TEST_CASE("Original saved Guide inspector focus retains effect history and exposes authored versus Single preparation",
          "[cycle][vertex-property-edits][original-vertex-scalars]") {
    for (bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(true, realtime);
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
        auto& watcher = fixture.repo.get<EditWatcher>("EditWatcher");
        juce::Array<const juce::UndoableAction*> actions;
        watcher.getUndoManager().getActionsInCurrentTransaction(actions);
        REQUIRE(actions.size() == 1);
        auto* action = const_cast<ResponsiveUndoableAction*>(dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst()));
        REQUIRE(action != nullptr);
        action->handleUpdateNowIfNeeded();
        const double edited = feedback.commandValue(CycDelay::Feedback);
        auto& guide = fixture.repo.get<GuideCurvePanel>("GuideCurvePanel");
        auto* mesh = guide.getMesh();
        REQUIRE(mesh != nullptr);
        REQUIRE(mesh->getNumVerts() == 6);
        const auto pair = std::minmax_element(mesh->getVerts().begin(), mesh->getVerts().end(), [](auto* a, auto* b) {
            return a->values[Vertex::Amp] < b->values[Vertex::Amp];
        });
        auto& slider = fixture.focusSelection(guide, CycleTour::TargAmpSlider, { *pair.first, *pair.second });
        REQUIRE(guide.getSelectedMovingVerts().size() == 2);
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            auto* row = dynamic_cast<juce::Slider*>(fixture.panel.getComponent(scalarTargets[dimension]));
            REQUIRE(row != nullptr);
            REQUIRE(row->isEnabled() == (dimension == Vertex::Phase || dimension == Vertex::Amp || dimension == Vertex::Curve));
        }
        const auto* displayed = dynamic_cast<const HSlider*>(&slider);
        REQUIRE(displayed != nullptr);
        REQUIRE(displayed->name == "y");
        const auto name = juce::String("scalar-guide-y-rt") + juce::String(int(realtime));
        const auto shaped = scalarTwice(fixture, guide, *mesh, slider, Vertex::Amp, { 0.99, 0.713456789123 }, name);
        watcher.undo();
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        action->handleUpdateNowIfNeeded();
        REQUIRE(feedback.commandValue(CycDelay::Feedback) == original);
        requireMesh(*mesh, shaped);
        watcher.redo();
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        action->handleUpdateNowIfNeeded();
        REQUIRE(feedback.commandValue(CycDelay::Feedback) == edited);
        requireMesh(*mesh, shaped);
    }
}
