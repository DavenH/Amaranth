#include <cstdint>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Array/ScopedAlloc.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <Util/CommonEnums.h>

#include "Support/CycleTestHarness.h"
#include "../EnvRasterizerServices.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../UI/Panels/Morphing/MorphPanel.h"
#include "../../UI/VisualDsp.h"
#include "../../Util/CycleEnums.h"

using Catch::Approx;
using CycleTestSupport::CycleTestHarness;
using CycleTestSupport::ScopedPresetLoadSuppression;

namespace {
    struct AuthoredEnvelope {
        const char* preset;
        int group;
        float sampleTime;
    };

    const AuthoredEnvelope fixtures[] {
        { "31BMI.cyc", LayerGroups::GroupScratch, 0.04f },
        { "AcidStab.cyc", LayerGroups::GroupVolume, 0.3f }
    };

    EnvRasterizer& openGraphicEnvelope(SingletonRepo& repo, const AuthoredEnvelope& fixture) {
        const juce::File preset(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + fixture.preset);
        REQUIRE(preset.existsAsFile());
        REQUIRE(repo.get<Document>("Document").open(preset.getFullPathName()));

        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        auto* mesh = library.getEnvMesh(fixture.group, 0);
        auto* props = library.getEnvProps(fixture.group, 0);
        REQUIRE(mesh != nullptr);
        REQUIRE(props != nullptr);
        props->active = true;
        props->tempoSync = false;
        props->logarithmic = false;
        props->scale = 1;
        repo.get<GuideCurveRuntime>("GuideCurveRuntime").prepareAllTables();

        auto& rasterizer = fixture.group == LayerGroups::GroupScratch
                ? repo.get<EnvScratchRast>("EnvScratchRast").get()
                : repo.get<EnvVolumeRast>("EnvVolumeRast").get();
        rasterizer.setMesh(mesh);
        return rasterizer;
    }

    void prepareEnvelope(EnvRasterizer& rasterizer, Mesh* mesh, const MorphPosition& position) {
        rasterizer.setMesh(mesh);
        rasterizer.setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue));
        rasterizer.setWantOneSamplePerCycle(false);
        rasterizer.setToOverrideDim(false);
        rasterizer.setMorphPosition(position);
        rasterizer.setMode(EnvRasterizer::NormalState);
        rasterizer.setCalcDepthDimensions(false);
    }

    void requirePosition(const MorphPosition& actual, const MorphPosition& expected) {
        for (int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
            CAPTURE(dimension);
            CHECK(actual[dimension].getCurrentValue() == expected[dimension].getCurrentValue());
            CHECK(actual[dimension].getTargetValue() == expected[dimension].getTargetValue());
            CHECK(actual[dimension].getPastCurrentValue() == expected[dimension].getPastCurrentValue());
        }
    }

    void renderTimeOracle(EnvRasterizer& oracle, SingletonRepo& repo,
                          const AuthoredEnvelope& fixture, Buffer<float> output) {
        const std::uint32_t seed = 0x454e5600u + static_cast<std::uint32_t>(fixture.group);
        oracle.updateOffsetSeeds(
                repo.get<MeshLibrary>("MeshLibrary").getLayerGroup(fixture.group).size(),
                GuideCurveProvider::tableSize,
                Rasterization::GuideCurveSeed::visualization(seed));
        oracle.setNoiseSeed(static_cast<int>(seed % GuideCurveProvider::tableSize));
        oracle.setLowresCurves(fixture.group != LayerGroups::GroupScratch);
        oracle.setMode(EnvRasterizer::NormalState);
        oracle.renderWaveformOnly(oracle.getCurrentMesh());
        oracle.validateState();
        REQUIRE(oracle.sampler().isSampleable());

        oracle.resetGraphicParams();
        const double delta = 1.0f / output.size();
        oracle.renderToBuffer(output.size(), delta, EnvRasterizer::graphicIndex,
                            *repo.get<MeshLibrary>("MeshLibrary").getEnvProps(fixture.group, 0), 1.0f);
        REQUIRE(oracle.getRenderBuffer().size() == output.size());
        oracle.getRenderBuffer().copyTo(output);
        output.clip(0.0f, 1.0f);
    }
}

TEST_CASE("Visual envelope time rendering resolves each new morph target without snapping audio",
          "[cycle][graphics][graphic-envelope-morph][rasterization]") {
    for (const auto& fixture : fixtures) {
        for (bool doRestore : { false, true }) {
            DYNAMIC_SECTION(fixture.preset << " time restore=" << doRestore) {
                CycleTestHarness harness;
                auto& repo = harness.getRepo();
                ScopedPresetLoadSuppression suppression(repo);
                auto& graphic = openGraphicEnvelope(repo, fixture);
                auto& visual = repo.get<VisualDsp>("VisualDsp");
                auto* props = repo.get<MeshLibrary>("MeshLibrary").getEnvProps(fixture.group, 0);
                repo.get<Settings>("Settings").getGlobalSetting(AppSettings::CurrentMorphAxis) = Vertex::Time;

                const MorphPosition initial(0.0f, 0.35f, 0.1f);
                auto& provider = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
                EnvRasterizer oracle(&provider, "ExplicitGraphicTimePosition");
                EnvRasterizer audio(&provider, "IndependentSmoothedAudioEnvelope");
                for (auto* rasterizer : { &graphic, &oracle, &audio }) {
                    prepareEnvelope(*rasterizer, graphic.getCurrentMesh(), initial);
                }
                audio.updateValue(CommonEnums::BlueDim, 0.9f);
                const MorphPosition audioPosition = audio.getMorphPosition();
                REQUIRE(audioPosition.blue.getCurrentValue() != audioPosition.blue.getTargetValue());

                ScopedAlloc<float> actual(256);
                ScopedAlloc<float> expected(256);
                ScopedAlloc<float> previous(256);
                ScopedAlloc<float> zoom(256);
                zoom.ramp();
                renderTimeOracle(oracle, repo, fixture, expected);
                previous.set(-1.0f);
                visual.rasterizeEnv(previous, zoom, fixture.group, graphic, doRestore, props);
                REQUIRE(previous.normDiffL2(expected) < 1.0e-5f);

                for (float blue : { 0.4f, 0.8f }) {
                    CAPTURE(blue);
                    const float previousBlue = graphic.getMorphPosition().blue.getCurrentValue();
                    graphic.updateValue(CommonEnums::BlueDim, blue);
                    REQUIRE(graphic.getMorphPosition().blue.getCurrentValue() == previousBlue);
                    REQUIRE(graphic.getMorphPosition().blue.getTargetValue() == blue);
                    REQUIRE(previousBlue != blue);

                    const MorphPosition resolved(0.0f, 0.35f, blue);
                    oracle.setMorphPosition(resolved);
                    renderTimeOracle(oracle, repo, fixture, expected);
                    REQUIRE(expected.max() - expected.min() > 1.0e-3f);
                    REQUIRE(expected.normDiffL2(previous) > 1.0e-3f);

                    actual.set(-1.0f);
                    visual.rasterizeEnv(actual, zoom, fixture.group, graphic, doRestore, props);
                    CHECK(actual.normDiffL2(expected) < 1.0e-5f);
                    CHECK(actual.normDiffL2(previous) > 1.0e-3f);
                    CHECK(actual.min() >= 0.0f);
                    CHECK(actual.max() <= 1.0f);
                    requirePosition(graphic.getMorphPosition(), resolved);
                    requirePosition(audio.getMorphPosition(), audioPosition);
                    actual.copyTo(previous);
                }

                audio.getMorphPosition().update(128);
                CHECK(audio.getMorphPosition().blue.getCurrentValue() == Approx(0.5f));
                CHECK(audio.getMorphPosition().blue.getTargetValue() == 0.9f);
            }
        }
    }
}

TEST_CASE("Visual envelope morph sweeps sample explicit coordinates and restore the saved position",
          "[cycle][graphics][graphic-envelope-morph][rasterization]") {
    for (const auto& fixture : fixtures) {
        for (int dimension : { Vertex::Red, Vertex::Blue }) {
            for (bool doRestore : { false, true }) {
                DYNAMIC_SECTION(fixture.preset << " dimension=" << dimension << " restore=" << doRestore) {
                    CycleTestHarness harness;
                    auto& repo = harness.getRepo();
                    ScopedPresetLoadSuppression suppression(repo);
                    auto& graphic = openGraphicEnvelope(repo, fixture);
                    auto& visual = repo.get<VisualDsp>("VisualDsp");
                    auto* props = repo.get<MeshLibrary>("MeshLibrary").getEnvProps(fixture.group, 0);
                    repo.get<Settings>("Settings").getGlobalSetting(AppSettings::CurrentMorphAxis) = dimension;
                    repo.get<MorphPanel>("MorphPanel").setValue(Vertex::Time, fixture.sampleTime);

                    const MorphPosition original(0.0f, 0.35f, 0.65f);
                    auto& provider = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
                    EnvRasterizer oracle(&provider, "ExplicitGraphicSweepPosition");
                    prepareEnvelope(graphic, graphic.getCurrentMesh(), original);
                    prepareEnvelope(oracle, graphic.getCurrentMesh(), original);
                    oracle.setLowresCurves(true);

                    ScopedAlloc<float> actual(33);
                    ScopedAlloc<float> expected(33);
                    ScopedAlloc<float> zoom(33);
                    zoom.ramp(0.05f, 0.9f / (zoom.size() - 1));
                    for (int index = 0; index < zoom.size(); ++index) {
                        MorphPosition position = original;
                        position[dimension].setValueDirect(zoom[index]);
                        oracle.setMorphPosition(position);
                        oracle.renderWaveformOnly(oracle.getCurrentMesh());
                        auto sampler = oracle.sampler();
                        CAPTURE(index, zoom[index]);
                        REQUIRE(sampler.isSampleableAt(fixture.sampleTime));
                        int sampleIndex = 0;
                        expected[index] = sampler.sampleAt(fixture.sampleTime, sampleIndex);
                    }
                    expected.clip(0.0f, 1.0f);
                    REQUIRE(expected.min() > 0.0f);
                    REQUIRE(expected.normDiffL2(zoom) > 1.0e-3f);
                    if (dimension == Vertex::Blue) {
                        // Both authored meshes vary across Blue; Red may legitimately be flat.
                        REQUIRE(expected.max() - expected.min() > 1.0e-3f);
                    }

                    actual.set(-1.0f);
                    visual.rasterizeEnv(actual, zoom, fixture.group, graphic, doRestore, props);
                    for (int index = 0; index < zoom.size(); ++index) {
                        CAPTURE(index, zoom[index]);
                        CHECK(actual[index] == Approx(expected[index]).margin(1.0e-6f));
                    }
                    CHECK(actual.min() >= 0.0f);
                    CHECK(actual.max() <= 1.0f);
                    requirePosition(graphic.getMorphPosition(), original);
                }
            }
        }
    }
}
