#include <algorithm>
#include <array>
#include <cstdlib>
#include <functional>
#include <memory>
#include <thread>

#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/Doc/Document.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Curve.h>
#include <Curve/CurveTableLease.h>

#include <Util/ScopedFunction.h>

#include "Support/ColdBootstrapState.h"
#include "Support/ColdBootstrapTestHome.h"
#include "Support/EnvelopeConstructionObservations.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleMorphDocument.h"
#include "../CycleLayerGroups.h"
#include "../CycleMeshSeed.h"
#include "../CycleEnvelopeDefaults.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../Audio/SynthAudioSource.h"

namespace {

    void requireNoPresentation() {
      #if CYCLE_COLD_HEADLESS
        REQUIRE(juce::MessageManager::getInstanceWithoutCreating() == nullptr);
      #endif
    }

    juce::var reference() {
        const char* path = std::getenv("AMARANTH_COLD_BOOTSTRAP_REFERENCE");
        if (path == nullptr) {
            SKIP("Supply the independently frozen actual MainAppWindow cold-state JSON");
        }
        const juce::File file(juce::String::fromUTF8(path));
        REQUIRE(file.existsAsFile());
        const auto result = juce::JSON::parse(file);
        REQUIRE(result.getDynamicObject() != nullptr);
        return result;
    }

    void requireEqual(const juce::var& actual, const juce::var& expected) {
        REQUIRE(juce::JSON::toString(actual) == juce::JSON::toString(expected));
    }

    std::array<float, 2 * Curve::resolution> curveOutput() {
        Curve curve(Intercept(0.f, 0.1f), Intercept(0.4f, 0.8f, nullptr, 0.57f), Intercept(1.f, 0.3f));
        curve.setShouldInterpolate(true);
        curve.recalculateCurve();
        std::array<float, 2 * Curve::resolution> output;
        std::copy_n(curve.transformX, Curve::resolution, output.begin());
        std::copy_n(curve.transformY, Curve::resolution, output.begin() + Curve::resolution);
        return output;
    }

    bool publishWhileOldSourceGateIsHeld(Waveshaper& effect, juce::CriticalSection& oldSourceGate) {
        juce::WaitableEvent held;
        juce::WaitableEvent release;
        bool acquired = false;
        bool releasedByTest = false;
        {
            std::thread holder([&] {
                const juce::ScopedLock lock(oldSourceGate);
                held.signal();
                // A stale binding must fail the test, not deadlock its control-thread writer.
                releasedByTest = release.wait(5000);
            });
            ScopedLambda join([] {}, [&] {
                release.signal();
                holder.join();
            });
            acquired = held.wait(2000);
            if (acquired) {
                effect.rasterizerUpdates().update(Update);
            }
        }
        REQUIRE(acquired);
        return releasedByTest;
    }
}

TEST_CASE("Production cold engine constructs real backend without dispatch or source selection",
          "[cycle][cold-bootstrap]") {
    requireNoPresentation();
    ColdBootstrapProof::PrivateHome privateHome;
    {
        CycleEngineBootstrap engine;
        const auto before = ColdBootstrapProof::work();
        engine.initialiseCold(1);
        const auto after = ColdBootstrapProof::work();
        requireEqual(before, after);
        auto& repo = engine.repository();
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        REQUIRE(library.getNumGroups() == 11);
        REQUIRE(library.getLayerGroup(7).meshType == MeshLibrary::TypeEnvelope);
        REQUIRE(library.getLayerGroup(7).size() == 0);
        REQUIRE(library.getLayerGroup(8).meshType == MeshLibrary::TypeMesh);
        REQUIRE(library.getLayerGroup(8).size() == 1);
        REQUIRE(library.getEnvProps(8, 0) == nullptr);
        REQUIRE(engine.audioSource().synth.getNumVoices() == 12);
        for (int index = 0; index < engine.audioSource().synth.getNumVoices(); ++index) {
            auto* voice = dynamic_cast<SingletonAccessor*>(engine.audioSource().synth.getVoice(index));
            REQUIRE(voice != nullptr);
            REQUIRE(voice->getSingletonRepo() == &repo);
        }
        REQUIRE(repo.get<AudioHub>("AudioHub").getAudioSourceProcessor() == nullptr);
        REQUIRE(repo.getGuideCurveProviderPtr() == &engine.guideRuntime());
        REQUIRE(engine.guideRuntime().preparationCount() == 0);
        auto& morph = engine.morphDocument();
        CHECK(&repo.getMorphPosition() == &morph);
        morph.setValue(Vertex::Time, 0.83);
        const auto saved = repo.get<Document>("Document").exportSavableJSON("MorphPanel");
        CHECK(double(saved["position"]["time"]) == double(repo.getMorphPosition().getYellow()));
        morph.setValue(Vertex::Time, 0.42);
        CHECK(repo.getMorphPosition().getYellow() == 0.42f);
        REQUIRE(morph.readJSON(saved));
        CHECK(repo.getMorphPosition().getYellow() == 0.83f);
        juce::XmlElement xml("Preset");
        morph.writeXML(&xml);
        morph.setValue(Vertex::Time, 0.19);
        REQUIRE(morph.readXML(&xml));
        CHECK(repo.getMorphPosition().getYellow() == 0.83f);
        requireNoPresentation();
    }
    requireNoPresentation();
}

TEST_CASE("Production cold native domain equals independently frozen actual application state",
          "[cycle][cold-bootstrap][parity]") {
    const auto expected = reference();
    ColdBootstrapProof::PrivateHome privateHome;
    CycleEngineBootstrap engine;
    engine.initialiseCold(1);
    const auto actual = ColdBootstrapProof::capture(engine.repository());
    if (const char* output = std::getenv("AMARANTH_COLD_BOOTSTRAP_NATIVE_OUTPUT")) {
        const juce::File file(juce::String::fromUTF8(output));
        REQUIRE_FALSE(file.exists());
        REQUIRE(file.replaceWithText(juce::JSON::toString(actual)));
    }
    requireEqual(actual["groups"], expected["groups"]);
    requireEqual(actual["source"], expected["source"]);
    requireEqual(actual["settings"], expected["settings"]);
    for (const char* key : { "guideCount", "guideFills", "guideBakes" }) {
        requireEqual(actual[key], expected[key]);
    }
    const auto* expectedConstants = expected["constants"].getArray();
    const auto* actualConstants = actual["constants"].getArray();
    REQUIRE(expectedConstants != nullptr);
    REQUIRE(actualConstants != nullptr);
    // DocumentsDir/DocSettingsDir are produced by legacy Directories, not runtime configuration.
    REQUIRE(actualConstants->size() + 2 == expectedConstants->size());
    for (const auto& value : *actualConstants) {
        bool found = false;
        for (const auto& original : *expectedConstants) {
            if (value["key"] == original["key"]) {
                requireEqual(value, original);
                found = true;
                break;
            }
        }
        REQUIRE(found);
    }
    const auto preset = actual["preset"]["preset"];
    const auto originalPreset = expected["preset"]["preset"];
    for (const auto& property : preset.getDynamicObject()->getProperties()) {
        INFO(property.name.toString());
        requireEqual(property.value, originalPreset[property.name]);
    }
}

TEST_CASE("Cold construction seed guards and default completion ignore unrelated layer scale",
          "[cycle][cold-bootstrap][complexity]") {
    if (!MeshOperationDiagnostics::enabled()) {
        SKIP("Operation-count proof requires AMARANTH_ENABLE_MESH_DIAGNOSTICS");
    }
    ColdBootstrapProof::PrivateHome privateHome;
    for (int unrelated : { 0, 64 }) {
        CycleEngineBootstrap engine;
        engine.repository().instantiateRuntimeServices();
        engine.setConstants();
        engine.setDefaultSettings();
        auto& library = engine.repository().get<MeshLibrary>("MeshLibrary");
        REQUIRE(CycleMeshSeed::seedIfEmpty(library));
        for (int index = 0; index < unrelated; ++index) {
            library.addLayer(LayerGroups::GroupTime);
        }
        const auto before = ColdBootstrapProof::work();
        engine.initialiseCold(1);
        requireEqual(ColdBootstrapProof::work(), before);
        REQUIRE(engine.audioSource().synth.getNumVoices() == 12);
        REQUIRE(engine.guideRuntime().preparationCount() == 0);
        const auto guideFills = engine.guideRuntime().preparationCount();
        REQUIRE_FALSE(CycleMeshSeed::seedIfEmpty(library));
        REQUIRE_FALSE(CycleEnvelopeDefaults::initialiseIfNeeded(
                library.getCurrentEnvMesh(LayerGroups::GroupVolume), CycleEnvelopeDefaults::Kind::Volume,
                engine.morphDocument(), 0.001f));
        requireEqual(ColdBootstrapProof::work(), before);
        REQUIRE(engine.guideRuntime().preparationCount() == guideFills);
        REQUIRE(&engine.repository().getMorphPosition() == &engine.morphDocument());
        REQUIRE_FALSE(engine.morphDocument().usesLineDepthFor(Vertex::Phase));
        REQUIRE(library.getNumGroups() == 11);
    }
}

TEST_CASE("Cold composition binds real Unison notifications and IR resource access to the source gate",
          "[cycle][cold-bootstrap][bindings]") {
    ColdBootstrapProof::PrivateHome privateHome;
    CycleEngineBootstrap engine;
    engine.initialiseCold(1);
    auto& source = engine.audioSource();
    auto& unison = source.getUnison();
    REQUIRE(unison.setEnabled(true));
    REQUIRE(unison.setParameter(Unison::Order, 0.3, 0));
    REQUIRE(source.getNumUnisonVoices() == Unison::calcOrder(0.3));
    REQUIRE(engine.repository().get<AudioHub>("AudioHub").getAudioSourceProcessor() == nullptr);

    for (bool retired : { false, true }) {
        if (retired) {
            const int previousOrder = source.getNumUnisonVoices();
            engine.quiesce();
            REQUIRE(unison.setParameter(Unison::Order, 0.6, 0));
            REQUIRE(unison.getOrder(false) != previousOrder);
            REQUIRE(source.getNumUnisonVoices() == previousOrder);
        }
        bool couldEnterSourceGate = true;
        {
            const IrModeller::ResourceAccess access(source.getIrModeller());
            std::thread probe([&] {
                couldEnterSourceGate = source.getLock().tryEnter();
                if (couldEnterSourceGate) {
                    source.getLock().exit();
                }
            });
            probe.join();
        }
        REQUIRE(couldEnterSourceGate == retired);
    }
    requireNoPresentation();
}

TEST_CASE("Quiesced Waveshaper publishes resources while its former source gate is held off thread",
          "[cycle][cold-bootstrap][bindings][waveshaper-retirement]") {
    ColdBootstrapProof::PrivateHome privateHome;
    CycleEngineBootstrap engine;
    engine.initialiseCold(1);
    auto& source = engine.audioSource();
    auto& effect = source.getWaveshaper();
    auto* mesh = engine.repository().get<MeshLibrary>("MeshLibrary")
            .getCurrentMesh(LayerGroups::GroupWaveshaper);
    REQUIRE(mesh != nullptr);
    REQUIRE(mesh->getNumVerts() == 4);
    REQUIRE(effect.setEnabled(true));
    const auto before = effect.renderProduct();
    REQUIRE(before.isSampleable());
    REQUIRE(before.waveY().size() > 0);
    float transferBefore = 0.75f;
    effect.linInterpTable(transferBefore);

    engine.quiesce();
    mesh->getVerts()[1]->values[Vertex::Amp] = 0.7f;
    REQUIRE(publishWhileOldSourceGateIsHeld(effect, source.getLock()));
    const auto after = effect.renderProduct();
    REQUIRE(after.isSampleable());
    REQUIRE(after.waveY().size() == before.waveY().size());
    REQUIRE(after.waveY().get() != before.waveY().get());
    REQUIRE_FALSE(std::equal(before.waveY().get(), before.waveY().get() + before.waveY().size(),
                             after.waveY().get()));
    float transferAfter = 0.75f;
    effect.linInterpTable(transferAfter);
    REQUIRE(transferAfter == transferBefore);
    effect.updateDspSync();
    float refreshed = 0.75f;
    effect.linInterpTable(refreshed);
    REQUIRE(refreshed != transferBefore);
    requireNoPresentation();
}

TEST_CASE("Borrowed raw Curve storage survives every lease until its raw owner deletes it",
          "[cycle][cold-bootstrap][curve-lease][borrowed-raw-table]") {
    REQUIRE(Curve::table == nullptr);
    {
        ScopedLambda rawOwner([] { Curve::calcTable(); }, [] { Curve::deleteTable(); });
        auto* const rawTable = Curve::table;
        REQUIRE(rawTable != nullptr);
        const auto expected = curveOutput();
        REQUIRE(expected.front() != expected[Curve::resolution - 1]);
        for (bool firstDiesFirst : { false, true }) {
            {
                auto first = std::make_unique<CurveTableLease>();
                auto second = std::make_unique<CurveTableLease>();
                REQUIRE(Curve::table == rawTable);
                REQUIRE(curveOutput() == expected);
                if (firstDiesFirst) {
                    first.reset();
                } else {
                    second.reset();
                }
                REQUIRE(Curve::table == rawTable);
                REQUIRE(curveOutput() == expected);
            }
            REQUIRE(Curve::table == rawTable);
            REQUIRE(curveOutput() == expected);
        }
    }
    REQUIRE(Curve::table == nullptr);
}

TEST_CASE("Shared Curve leases retain numerical storage through overlapping engine lifetimes",
          "[cycle][cold-bootstrap][curve-lease]") {
    for (bool firstDiesFirst : { false, true }) {
        auto first = std::make_unique<CurveTableLease>();
        auto** const table = Curve::table[0];
        const float original = Curve::table[0][73][17];
        auto second = std::make_unique<CurveTableLease>();
        if (firstDiesFirst) {
            first.reset();
        } else {
            second.reset();
        }
        REQUIRE(Curve::table[0] == table);
        REQUIRE(Curve::table[0][73][17] == original);
        auto replacement = std::make_unique<CurveTableLease>();
        REQUIRE(Curve::table[0][73][17] == original);
    }
}
