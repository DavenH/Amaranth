#ifdef CYCLE_EFFECTS_HEADLESS

#include <atomic>
#include <cstdlib>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "Support/HeadlessRealSource.h"
#include "../CycleEffectsDocument.h"

namespace {
    using juce::String;
    using juce::var;
    using RealSourceTestSupport::HeadlessRealSource;

    var oracle() {
        const char* path = std::getenv("AMARANTH_EFFECTS_DOCUMENT_REFERENCE");
        if (path == nullptr) {
            SKIP("Set AMARANTH_EFFECTS_DOCUMENT_REFERENCE to the original aggregate artifact");
        }
        const auto result = juce::JSON::parse(juce::File(String::fromUTF8(path)));
        REQUIRE(result.getDynamicObject() != nullptr);
        return result;
    }

    void requireEqual(const var& actual, const var& expected) {
        const bool equal = juce::JSON::toString(actual) == juce::JSON::toString(expected);
        if (!equal) {
            if (const char* path = std::getenv("AMARANTH_EFFECTS_DOCUMENT_MISMATCH")) {
                auto mismatch = PresetJson::object();
                mismatch->setProperty("actual", actual);
                mismatch->setProperty("expected", expected);
                REQUIRE(juce::File(String::fromUTF8(path)).replaceWithText(
                        juce::JSON::toString(PresetJson::toVar(mismatch))));
            }
        }
        REQUIRE(equal);
    }

    struct RestoreObserver : CycleEffectsDocument::Listener {
        void effectRestored(const Effect* effect, CycleEffectsDocument::Format format, bool accepted) override {
            effects.push_back(effect);
            formats.push_back(format);
            results.push_back(accepted);
        }

        void clear() {
            effects.clear();
            formats.clear();
            results.clear();
        }

        std::vector<const Effect*> effects;
        std::vector<CycleEffectsDocument::Format> formats;
        std::vector<bool> results;
    };

    struct Slot : Savable, SingletonAccessor {
        Slot(SingletonRepo* repo, const String& name) : SingletonAccessor(repo, name) {
        }
        void writeXML(juce::XmlElement*) const override {
        }
        bool readXML(const juce::XmlElement*) override { return true; }
        var writeJSON() const override { return var(true); }
    };
}

TEST_CASE("Headless aggregate reproduces every original six-effect state and genuine source trace",
          "[effects-document][headless][parity]") {
    const auto reference = oracle();
    const auto& cases = reference.getDynamicObject()->getProperties();
    REQUIRE(cases.size() == 13);
    for (int index = 0; index < cases.size(); ++index) {
        INFO("headless aggregate case=" << cases.getName(index).toString().toStdString());
        const auto expected = cases.getValueAt(index);
        const auto input = PresetJson::property(expected, "input");
        HeadlessRealSource fixture(input);
        fixture.load(input);
        auto& effects = *fixture.effectsDocument;
        REQUIRE(effects.readJSON(PresetJson::property(expected, "seed")));
        // The captured pre-load selector action publishes this existing persistence projection.
        // It does not select a voice inside the engine or change any voice's audio parameters.
        fixture.unison.projectVoiceParameters(PresetJson::intProperty(
                PresetJson::property(expected, "displaysBefore"), "selectedUnisonVoice"));
        requireEqual(effects.writeJSON(), PresetJson::property(expected, "before"));
        fixture.document.getDetails().setProductVersion(PresetJson::doubleProperty(expected, "productVersion"));
        bool accepted;
        if (PresetJson::stringProperty(expected, "kind") == "xml") {
            const auto request = juce::parseXML(PresetJson::stringProperty(expected, "request"));
            REQUIRE(request != nullptr);
            accepted = effects.readXML(request.get());
        } else {
            accepted = effects.readJSON(PresetJson::property(expected, "request"));
        }
        REQUIRE(accepted == PresetJson::boolProperty(expected, "accepted"));
        requireEqual(effects.writeJSON(), PresetJson::property(expected, "after"));
        juce::XmlElement saved("Preset");
        effects.writeXML(&saved);
        REQUIRE(saved.toString() == PresetJson::stringProperty(expected, "xml"));
        requireEqual(fixture.document.exportSavableJSON("EffectGuiRegistry"),
                     PresetJson::property(expected, "exportAlias"));
        requireEqual(RealSourceTestSupport::section(fixture.document.exportPresetJSON(), "effects"),
                     PresetJson::property(expected, "exportSection"));
        RealSourceTestSupport::prepareSource(fixture.repo, 44100.0, RealSourceTestSupport::initialModWheel);
        fixture.source->updateParametersToTargetForTesting();
        requireEqual(RealSourceTestSupport::renderTrace(fixture.repo), PresetJson::property(expected, "audio"));
        requireEqual(effects.writeJSON(), PresetJson::property(expected, "afterAudio"));
    }
}

TEST_CASE("Aggregate preserves attempt order JSON continuation XML early return and Document version",
          "[effects-document][headless][ordering][missing][version]") {
    HeadlessRealSource fixture(HeadlessRealSource::smokeInput());
    auto& owner = *fixture.effectsDocument;
    RestoreObserver observer;
    auto subscription = owner.subscribe(observer);
    REQUIRE_FALSE(owner.readJSON(var()));
    const std::vector<const Effect*> expected {
            &fixture.ir, &fixture.unison, &fixture.waveshaper,
            &fixture.delay, &fixture.reverb, &fixture.equalizer };
    REQUIRE(observer.effects == expected);
    REQUIRE(observer.results == std::vector<bool>(6, false));
    for (auto format : observer.formats) {
        REQUIRE(format == CycleEffectsDocument::Format::JSON);
    }
    observer.clear();
    juce::XmlElement missing("Preset");
    REQUIRE_FALSE(owner.readXML(&missing));
    REQUIRE(observer.effects.empty());
    missing.createNewChildElement("Effects");
    REQUIRE_FALSE(owner.readXML(&missing));
    REQUIRE(observer.effects == std::vector<const Effect*>(expected.begin(), expected.begin() + 3));
    REQUIRE(observer.results == std::vector<bool>({ true, true, false }));
    observer.clear();
    const auto state = owner.writeJSON();
    fixture.document.getDetails().setProductVersion(1.4);
    auto reverb = PresetJson::property(state, "Reverb");
    reverb.getDynamicObject()->setProperty("knobs", var(juce::Array<var> { 0.1, 0.2, 0.8, 0.75, 0.2 }));
    REQUIRE(owner.readJSON(state));
    REQUIRE(fixture.reverb.parameters().parameterValue(ReverbEffect::Highpass) == 0.05);
    REQUIRE(observer.effects == expected);
}

TEST_CASE("Aggregate keeps the original per-direct-effect lock boundary rather than locking all restores",
          "[effects-document][headless][locking]") {
    struct Progress : CycleEffectsDocument::Listener {
        void effectRestored(const Effect*, CycleEffectsDocument::Format, bool) override {
            if (++attempts == 3) {
                firstThree.signal();
            }
        }
        std::atomic<int> attempts {};
        juce::WaitableEvent firstThree;
    } progress;
    HeadlessRealSource fixture(HeadlessRealSource::smokeInput());
    auto subscription = fixture.effectsDocument->subscribe(progress);
    juce::WaitableEvent completed;
    bool accepted = true;
    bool reachedFirstThree;
    bool finishedWhileHeld;
    std::thread restore;
    {
        const juce::ScopedLock audio(fixture.source->getLock());
        restore = std::thread([&] {
            accepted = fixture.effectsDocument->readJSON(var());
            completed.signal();
        });
        reachedFirstThree = progress.firstThree.wait(2000);
        finishedWhileHeld = completed.wait(100);
    }
    restore.join();
    REQUIRE(reachedFirstThree);
    REQUIRE_FALSE(finishedWhileHeld);
    REQUIRE_FALSE(accepted);
    REQUIRE(progress.attempts.load() == 6);
}

TEST_CASE("Effects binding retains its ordered slot and legacy export alias without a legacy object",
          "[effects-document][headless][binding]") {
    HeadlessRealSource fixture(HeadlessRealSource::smokeInput());
    Document document(&fixture.repo);
    Slot before(&fixture.repo, "before");
    Slot after(&fixture.repo, "after");
    document.bindSection(before, before, "before", "before");
    document.bindSection(after, after, "after", "after");
    CycleEffectsDocument owner(&fixture.repo, document, fixture.source->getLock(), fixture.ir,
            fixture.unison, fixture.waveshaper, fixture.delay, fixture.reverb, fixture.equalizer);
    document.registerSavable(&before);
    document.registerSavable(&owner);
    document.registerSavable(&after);
    const auto preset = PresetJson::property(document.exportPresetJSON(), "preset");
    const auto& properties = preset.getDynamicObject()->getProperties();
    REQUIRE(properties.getName(1) == juce::Identifier("before"));
    REQUIRE(properties.getName(2) == juce::Identifier("effects"));
    REQUIRE(properties.getName(3) == juce::Identifier("after"));
    requireEqual(document.exportSavableJSON("EffectGuiRegistry"), owner.writeJSON());
    REQUIRE(document.exportSavableJSON("CycleEffectsDocument").isVoid());
    owner.detach();
    REQUIRE(RealSourceTestSupport::section(document.exportPresetJSON(), "effects").isVoid());
    REQUIRE(document.exportSavableJSON("EffectGuiRegistry").isVoid());
}

TEST_CASE("Effects subscriptions tolerate consumer-first and owner-first destruction",
          "[effects-document][headless][lifetime]") {
    HeadlessRealSource fixture(HeadlessRealSource::smokeInput());
    RestoreObserver observer;
    auto owner = std::make_unique<CycleEffectsDocument>(&fixture.repo, fixture.document,
            fixture.source->getLock(), fixture.ir, fixture.unison, fixture.waveshaper,
            fixture.delay, fixture.reverb, fixture.equalizer);
    auto subscription = owner->subscribe(observer);
    const auto state = owner->writeJSON();
    REQUIRE(owner->readJSON(state));
    REQUIRE(observer.effects.size() == 6);
    SECTION("Consumer releases first") {
        subscription.reset();
        REQUIRE(owner->readJSON(state));
        REQUIRE(observer.effects.size() == 6);
        owner.reset();
    }
    SECTION("Owner releases first") {
        owner.reset();
        subscription.reset();
        REQUIRE(observer.effects.size() == 6);
    }
}

#endif
