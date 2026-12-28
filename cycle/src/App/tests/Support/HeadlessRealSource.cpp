#include <initializer_list>

#include <catch2/catch_test_macros.hpp>


#include "HeadlessRealSource.h"
#include "../../CycleMeshLibraryConfig.h"
#include "../../../Util/CycleEnums.h"

namespace RealSourceTestSupport {
    RuntimeRepo::RuntimeRepo() {
        dummyStream = std::make_unique<juce::MemoryOutputStream>();
    }

    void RuntimeRepo::bind(SingletonAccessor& object) {
        // Match the repository's non-owning name binding without its optional UI auto-discovery.
        // The fixture explicitly registers real document endpoints below.
        hashes.set(object.getName(), &object);
    }

    void RuntimeRepo::forgetBindings() {
        hashes.clear();
        saveSources.clear();
    }

    HeadlessRealSource::HeadlessRealSource(const juce::var& input) {

        for (auto* object : std::initializer_list<SingletonAccessor*> {
                &constants, &settings, &document, &watcher, &library, &hub,
                &memory, &regions, &modulation, &delay, &unison, &reverb,
                &equalizer, &ir, &waveshaper }) {
            repo.bind(*object);
        }
        configureHeadless(repo, PresetJson::property(input, "configuration"));
        seedLibrary();
        guides = std::make_unique<GuideCurveRuntime>(&repo);
        repo.bind(*guides);
        repo.setGuideCurveProvider(guides.get());
        source = std::make_unique<SynthAudioSource>(&repo, PresetJson::intProperty(input, "seedSalt"));
        repo.bind(*source);
        layers = std::make_unique<OscillatorLayerState>(&repo, source->getLock());
        repo.bind(*layers);
        source->setUnison(&unison);
        source->setDelay(&delay);
        source->setReverb(&reverb);
        source->setEqualizer(&equalizer);
        source->setIrModeller(&ir);
        source->setWaveshaper(&waveshaper);
        unison.bindOrderChanged([this] { source->unisonOrderChanged(); }, source->getLock());
        ir.bindAudioLock(source->getLock());
        waveshaper.bindAudioLock(source->getLock());
        initializeProcessors();
        attachDocument();
    }

    void HeadlessRealSource::initializeProcessors() {
        regions.init();
        source->init();
        modulation.init();
        equalizer.init();
        ir.init();
        waveshaper.init();
        hub.addListener(&ir);
        ir.samplerateChanged(hub.getSampleRate());
        ir.bufferSizeChanged(hub.getBufferSize());
    }

    void HeadlessRealSource::attachDocument() {
        auto& currentGroup = settings.getGlobalSetting(AppSettings::CurrentEnvGroup);
        currentGroup = LayerGroups::GroupVolume;
        meshDocument = std::make_unique<CycleMeshDocument>(&repo, library, document, currentGroup);
        meshDocument->attach();
        document.registerSavable(&library);
        oscillatorDocument = std::make_unique<CycleOscillatorDocument>(&repo, document, *source);
        repo.bind(*oscillatorDocument);
        document.registerSavable(oscillatorDocument.get());
        document.registerSavable(&settings);
        document.registerSavable(&modulation);
        document.registerSavable(guides.get());
        document.registerSavable(meshDocument.get());
        effectsDocument = std::make_unique<CycleEffectsDocument>(&repo, document, source->getLock(),
                ir, unison, waveshaper, delay, reverb, equalizer);
        repo.bind(*effectsDocument);
        document.registerSavable(effectsDocument.get());
    }

    HeadlessRealSource::~HeadlessRealSource() {
        source->allNotesOff();
        hub.setAudioSourceProcessor(nullptr);
        modulation.unbindSink();
        effectsDocument->detach();
        oscillatorDocument.reset();
        meshDocument->detach();
        guides->detach();
        unison.bindOrderChanged({}, hub.getLock());
        ir.bindAudioLock(hub.getLock());
        waveshaper.bindAudioLock(hub.getLock());
        source.reset();
        layers.reset();
        repo.forgetBindings();

    }

    void HeadlessRealSource::seedLibrary() {
        CycleMeshLibraryConfig::configure(library);
        for (int group = 0; group <= LayerGroups::GroupIrModeller; ++group) {
            const bool envelope = group <= LayerGroups::GroupScratch || group == LayerGroups::GroupWavePitch;
            library.addGroup(envelope ? MeshLibrary::TypeEnvelope : MeshLibrary::TypeMesh);
            library.addLayer(group);
        }
    }


    void HeadlessRealSource::load(const juce::var& input) {
        source->allNotesOff();
        oscillatorDocument->applyStartupDefaults();
        const auto root = PresetJson::property(input, "root");
        juce::MemoryOutputStream compressed;
        {
            juce::GZIPCompressorOutputStream compressor(&compressed, 5);
            REQUIRE(compressor.writeText(juce::JSON::toString(root), false, false, nullptr));
        }
        juce::MemoryInputStream stream(compressed.getData(), compressed.getDataSize(), false);
        REQUIRE(document.open(&stream));

    }

    juce::var HeadlessRealSource::smokeInput() {
        const juce::File file(juce::String(CYCLE_SOURCE_DIR)
                + "/src/App/tests/Support/RealSourceInput.json");
        REQUIRE(file.existsAsFile());
        auto input = juce::JSON::parse(file);
        REQUIRE(input.getDynamicObject() != nullptr);
        input.getDynamicObject()->setProperty("root", presetRoot("Epiano2.cyc"));
        input.getDynamicObject()->setProperty("sampleRate", 44100.0);
        return input;
    }
}
