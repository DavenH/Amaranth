#if CYCLE_COLD_WITH_NATIVE

#include <algorithm>
#include <array>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/MeshLibrary.h>
#include <App/GraphicProductsSource.h>
#include <App/SingletonRepo.h>
#include <App/TimeGraphicSource.h>
#include <Curve/Curve.h>

#include <domain/PresetSession.h>

#include "Support/CycleTestHarness.h"
#include "Support/ColdBootstrapTestHome.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleLayerGroups.h"
#include "../../Audio/SynthAudioSource.h"

namespace {

    struct NativeDocument {
        NativeDocument() {
            engine.initialiseCold(1);
            engine.constructVisualDsp();
            engine.constructGraphicRasterizers();
            engine.initialiseGraphicServices();
            session = std::make_unique<CycleQt::PresetSession>(engine);
            products = std::make_unique<GraphicProductsSource>(engine.repository());
            time = std::make_unique<TimeGraphicSource>(engine.repository());
        }

        TimeGraphicSource::Publication render() {
            REQUIRE(products->prepare(24).status == GraphicProductsSource::Status::Ready);
            auto result = time->prepareCrossSection();
            REQUIRE(result.status == TimeGraphicSource::Status::Ready);
            return result;
        }

        CycleEngineBootstrap engine;
        std::unique_ptr<CycleQt::PresetSession> session;
        std::unique_ptr<GraphicProductsSource> products;
        std::unique_ptr<TimeGraphicSource> time;
    };

    void requireViewerStillRenders(NativeDocument& viewer) {
        const auto prepared = viewer.time->counts().crossSections;
        const auto original = viewer.render();
        const auto originalX = original.snapshot.waveX();
        const auto originalY = original.snapshot.waveY();
        REQUIRE(originalX.size() > 0);
        const std::vector<float> frozenX(originalX.get(), originalX.get() + originalX.size());
        const std::vector<float> frozenY(originalY.get(), originalY.get() + originalY.size());
        const auto position = viewer.session->morph();
        viewer.session->setMorph(0.1f, 0.2f, 0.3f);
        const auto moved = viewer.render();
        REQUIRE(moved.snapshot.waveX().size() > 0);
        REQUIRE(std::equal(originalX.get(), originalX.get() + originalX.size(), frozenX.begin(), frozenX.end()));
        REQUIRE(std::equal(originalY.get(), originalY.get() + originalY.size(), frozenY.begin(), frozenY.end()));
        viewer.session->setMorph(position.time, position.red, position.blue);
        const auto restored = viewer.render();
        REQUIRE(viewer.time->counts().crossSections == prepared + 3);
        REQUIRE(restored.snapshot.waveX().size() == int(frozenX.size()));
        REQUIRE(restored.snapshot.waveY().size() == int(frozenY.size()));
        REQUIRE(std::equal(restored.snapshot.waveX().get(), restored.snapshot.waveX().get() + frozenX.size(), frozenX.begin()));
        REQUIRE(std::equal(restored.snapshot.waveY().get(), restored.snapshot.waveY().get() + frozenY.size(), frozenY.begin()));
    }

    void requireEngineStillRenders(CycleEngineBootstrap& engine) {
        auto& effect = engine.audioSource().getWaveshaper();
        auto* mesh = engine.repository().get<MeshLibrary>("MeshLibrary")
                .getCurrentMesh(LayerGroups::GroupWaveshaper);
        REQUIRE(mesh != nullptr);
        REQUIRE(mesh->getNumVerts() == 4);
        const auto original = effect.renderProduct();
        REQUIRE(original.isSampleable());
        REQUIRE(original.waveY().size() > 0);
        const float originalAmplitude = mesh->getVerts()[1]->values[Vertex::Amp];
        mesh->getVerts()[1]->values[Vertex::Amp] = 0.7f;
        effect.rasterizerUpdates().update(Update);
        const auto changed = effect.renderProduct();
        REQUIRE(changed.isSampleable());
        REQUIRE(changed.waveY().size() == original.waveY().size());
        REQUIRE_FALSE(std::equal(original.waveY().get(), original.waveY().get() + original.waveY().size(),
                                 changed.waveY().get()));
        mesh->getVerts()[1]->values[Vertex::Amp] = originalAmplitude;
        effect.rasterizerUpdates().update(Update);
        const auto restored = effect.renderProduct();
        REQUIRE(restored.isSampleable());
        REQUIRE(restored.waveY().size() == original.waveY().size());
        REQUIRE(std::equal(original.waveY().get(), original.waveY().get() + original.waveY().size(),
                           restored.waveY().get()));
    }
}

TEST_CASE("Native viewer legacy consumers and production cold engine share Curve lifetime in every teardown order",
          "[cycle][cold-bootstrap-overlap][curve-lease]") {
    ColdBootstrapProof::PrivateHome privateHome;
    juce::ScopedJuceInitialiser_GUI events;
    const auto initialTable = Curve::table;
    const std::array<std::array<int, 3>, 6> orders {{
        {{ 0, 1, 2 }}, {{ 0, 2, 1 }}, {{ 1, 0, 2 }},
        {{ 1, 2, 0 }}, {{ 2, 0, 1 }}, {{ 2, 1, 0 }}
    }};
    for (const auto& order : orders) {
        auto viewer = std::make_unique<NativeDocument>();
        const auto path = juce::String(CYCLE_SOURCE_DIR) + "/content/presets/SimpleBass.cyc";
        REQUIRE(viewer->session->open(path.toStdString()));
        auto legacy = std::make_unique<CycleTestSupport::CycleTestHarness>();
        auto engine = std::make_unique<CycleEngineBootstrap>();
        engine->initialiseCold(1);
        auto* table = Curve::table;
        const auto sample = table[0][73][17];
        requireViewerStillRenders(*viewer);
        for (int index = 0; index < 3; ++index) {
            switch (order[static_cast<size_t>(index)]) {
                case 0: viewer.reset(); break;
                case 1: legacy.reset(); break;
                case 2: engine.reset(); break;
            }
            if (index < 2) {
                REQUIRE(Curve::table == table);
                REQUIRE(Curve::table[0][73][17] == sample);
                if (viewer != nullptr) {
                    requireViewerStillRenders(*viewer);
                }
            }
        }
        REQUIRE(Curve::table == initialTable);
    }
}

TEST_CASE("Two native viewers and two cold engines keep every surviving renderer alive in all teardown orders",
          "[cycle][cold-bootstrap-overlap][curve-lease][two-viewers-two-engines]") {
    ColdBootstrapProof::PrivateHome privateHome;
    juce::ScopedJuceInitialiser_GUI events;
    const auto initialTable = Curve::table;
    const auto path = juce::String(CYCLE_SOURCE_DIR) + "/content/presets/SimpleBass.cyc";
    for (bool enginesFirst : { false, true }) {
        std::array<int, 4> teardownOrder {{ 0, 1, 2, 3 }};
        do {
            CAPTURE(enginesFirst, teardownOrder);
            std::array<std::unique_ptr<NativeDocument>, 2> viewers;
            std::array<std::unique_ptr<CycleEngineBootstrap>, 2> engines;
            const std::array<int, 4> constructionOrder = enginesFirst
                    ? std::array<int, 4> {{ 2, 3, 0, 1 }}
                    : std::array<int, 4> {{ 0, 1, 2, 3 }};
            for (int owner : constructionOrder) {
                if (owner < 2) {
                    auto& viewer = viewers[static_cast<size_t>(owner)];
                    viewer = std::make_unique<NativeDocument>();
                    REQUIRE(viewer->session->open(path.toStdString()));
                } else {
                    const auto index = static_cast<size_t>(owner - 2);
                    engines[index] = std::make_unique<CycleEngineBootstrap>();
                    engines[index]->initialiseCold(static_cast<int>(index) + 1);
                }
            }
            auto* const table = Curve::table;
            REQUIRE(table != nullptr);
            const float sample = table[0][73][17];
            for (int owner : teardownOrder) {
                for (auto& viewer : viewers) {
                    if (viewer != nullptr) {
                        requireViewerStillRenders(*viewer);
                    }
                }
                for (auto& engine : engines) {
                    if (engine != nullptr) {
                        requireEngineStillRenders(*engine);
                    }
                }
                if (owner < 2) {
                    viewers[static_cast<size_t>(owner)].reset();
                } else {
                    engines[static_cast<size_t>(owner - 2)].reset();
                }
                if (owner != teardownOrder.back()) {
                    REQUIRE(Curve::table == table);
                    REQUIRE(Curve::table[0][73][17] == sample);
                }
            }
            REQUIRE(Curve::table == initialTable);
        } while (std::next_permutation(teardownOrder.begin(), teardownOrder.end()));
    }
}

#endif
