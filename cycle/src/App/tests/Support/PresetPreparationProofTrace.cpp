#include <atomic>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/PresetJson.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/Multisample.h>
#include <Audio/PitchedSample.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/Mesh.h>

#include "PresetPreparationProofTrace.h"
#include "RealSourceTrace.h"
#include "../../Initializer.h"
#include "../../../Audio/GuideCurveRuntime.h"
#include "../../../Audio/ModulationService.h"
#include "../../../Audio/SynthAudioSource.h"
#include "../../../UI/Panels/MainPanel.h"
#include "../../../Util/CycleEnums.h"

namespace PresetPreparationProof {
    namespace {
        juce::var dependencies(const MeshLibrary::LayerGroup& group) {
            auto result = PresetJson::object();
            for (const auto& entry : group.sources) {
                juce::Array<juce::var> sources;
                for (int source : entry.second) {
                    sources.add(source);
                }
                result->setProperty(juce::String(entry.first), juce::var(sources));
            }
            return PresetJson::toVar(result);
        }

        juce::var groupInventory(MeshLibrary& library) {
            juce::Array<juce::var> result;
            for (int index = 0; index < library.getNumGroups(); ++index) {
                const auto& group = library.getLayerGroup(index);
                auto item = PresetJson::object();
                item->setProperty("id", index);
                item->setProperty("meshType", group.meshType);
                item->setProperty("current", group.current);
                item->setProperty("layerCount", group.size());
                item->setProperty("sources", dependencies(group));
                juce::Array<juce::var> layers;
                for (const auto& layer : group.layers) {
                    auto shape = PresetJson::object();
                    shape->setProperty("envelopeMesh", dynamic_cast<EnvelopeMesh*>(layer.mesh) != nullptr);
                    shape->setProperty("envelopeProperties", dynamic_cast<MeshLibrary::EnvProps*>(layer.props) != nullptr);
                    shape->setProperty("vertices", layer.mesh != nullptr ? layer.mesh->getNumVerts() : 0);
                    shape->setProperty("cubes", layer.mesh != nullptr ? layer.mesh->getNumCubes() : 0);
                    if (layer.props != nullptr) {
                        shape->setProperty("scratchChannel", layer.props->scratchChan);
                    }
                    layers.add(PresetJson::toVar(shape));
                }
                item->setProperty("layers", juce::var(layers));
                result.add(PresetJson::toVar(item));
            }
            return juce::var(result);
        }

        juce::var sourceState(SingletonRepo& repo, bool initialControllerDefined) {
            auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
            auto& hub = repo.get<AudioHub>("AudioHub");
            auto result = PresetJson::object();
            result->setProperty("voiceSeedSalt", source.getVoiceSeedSalt());
            result->setProperty("voiceCount", source.synth.getNumVoices());
            result->setProperty("soundCount", source.synth.getNumSounds());
            result->setProperty("activeSynthProcessor", hub.getAudioSourceProcessor() == &source);
            result->setProperty("processorAttached", hub.getAudioSourceProcessor() != nullptr);
            result->setProperty("sampleRate", hub.getSampleRate());
            result->setProperty("blockSize", hub.getBufferSize());
            result->setProperty("gain", double(source.getOutputGain()));
            result->setProperty("lengthSeconds", double(source.getVoiceLengthSeconds()));
            result->setProperty("tempoScale", source.getTempoScale());
            result->setProperty("unisonAudioOrder", source.getUnison().getOrder(true));
            result->setProperty("unisonGraphicOrder", source.getUnison().getOrder(false));
            result->setProperty("initialControllerDefined", initialControllerDefined);
            // Cold pending-action values are not initialized by the production constructor.
            if (initialControllerDefined) {
                result->setProperty("lastModWheel", double(source.getLastModLevel()));
            }
            juce::Array<juce::var> notes;
            for (int index = 0; index < source.synth.getNumVoices(); ++index) {
                const auto* voice = source.synth.getVoice(index);
                auto note = PresetJson::object();
                note->setProperty("note", voice->getCurrentlyPlayingNote());
                note->setProperty("active", voice->isVoiceActive());
                notes.add(PresetJson::toVar(note));
            }
            result->setProperty("notes", juce::var(notes));
            return PresetJson::toVar(result);
        }

        juce::var loadSettings(const Settings& settings) {
            using namespace AppSettings;
            const std::pair<int, const char*> keys[] {
                    { IgnoringMessages, "ignoringMessages" },
                    { IgnoringEditMessages, "ignoringEditMessages" },
                    { CurrentEnvGroup, "currentEnvelopeGroup" },
                    { CurrentMorphAxis, "currentMorphAxis" },
                    { DrawWave, "drawWave" }, { WaveLoaded, "waveLoaded" },
                    { TimeEnabled, "timeEnabled" }, { FilterEnabled, "filterEnabled" },
                    { PhaseEnabled, "phaseEnabled" }, { ViewStage, "viewStage" } };
            auto result = PresetJson::object();
            for (const auto& key : keys) {
                result->setProperty(key.second, settings.getGlobalSettingValue(key.first));
            }
            return PresetJson::toVar(result);
        }

        juce::var sampleInventory(Multisample& samples) {
            juce::Array<juce::var> result;
            for (int index = 0; index < samples.size(); ++index) {
                const auto* sample = samples.getSampleAt(index);
                REQUIRE(sample != nullptr);
                auto item = PresetJson::object();
                item->setProperty("current", sample == samples.getCurrentSample());
                item->setProperty("meshLayer", sample->meshLayerIndex);
                item->setProperty("periodCount", static_cast<juce::int64>(sample->periods.size()));
                item->setProperty("fundamentalNote", sample->fundNote);
                result.add(PresetJson::toVar(item));
            }
            return juce::var(result);
        }
    }

  #if defined(_MSC_VER)
    __declspec(noinline)
  #elif defined(__GNUC__)
    __attribute__((noinline))
  #endif
    void phaseMarker(const char* phase) {
        juce::ignoreUnused(phase);
        std::atomic_signal_fence(std::memory_order_seq_cst);
    }

    Work measure(SingletonRepo& repo) {
        const auto& guides = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        return { MeshOperationDiagnostics::counts(), Mesh::getJsonReadCount(),
                 guides.preparationCount(), guides.waveformPreparationCount() };
    }

    juce::var difference(const Work& before, const Work& after) {
        auto result = PresetJson::object();
        result->setProperty("meshDiagnosticsEnabled", MeshOperationDiagnostics::enabled());
        result->setProperty("meshCopies", static_cast<juce::int64>(after.meshes.deepMeshCopies - before.meshes.deepMeshCopies));
        result->setProperty("vertexCopies", static_cast<juce::int64>(after.meshes.vertexCopies - before.meshes.vertexCopies));
        result->setProperty("ownerCopies", static_cast<juce::int64>(after.meshes.ownerEntriesCopied - before.meshes.ownerEntriesCopied));
        result->setProperty("jsonWrites", static_cast<juce::int64>(after.meshes.jsonWrites - before.meshes.jsonWrites));
        result->setProperty("xmlWrites", static_cast<juce::int64>(after.meshes.xmlWrites - before.meshes.xmlWrites));
        result->setProperty("jsonReads", static_cast<juce::int64>(after.reads - before.reads));
        result->setProperty("guideFills", static_cast<juce::int64>(after.guideFills - before.guideFills));
        result->setProperty("guideBakes", static_cast<juce::int64>(after.guideBakes - before.guideBakes));
        result->setProperty("includesObserverSerialization", true);
        return PresetJson::toVar(result);
    }

    juce::var captureState(SingletonRepo& repo, bool initialControllerDefined) {
        auto& document = repo.get<Document>("Document");
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        const auto& settings = repo.get<Settings>("Settings");
        const auto& guides = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        const auto& feedback = repo.get<ModulationService>("ModulationService").feedback();
        const auto& main = repo.get<MainPanel>("MainPanel");
        auto& ir = repo.get<SynthAudioSource>("SynthAudioSource").getIrModeller();
        auto result = PresetJson::object();
        const auto root = document.exportPresetJSON();
        result->setProperty("preset", root);
        juce::Array<juce::var> sections;
        const auto* preset = PresetJson::property(root, "preset").getDynamicObject();
        REQUIRE(preset != nullptr);
        const auto& properties = preset->getProperties();
        for (int index = 0; index < properties.size(); ++index) {
            sections.add(properties.getName(index).toString());
        }
        result->setProperty("sectionOrder", juce::var(sections));
        result->setProperty("configuration", RealSourceTestSupport::captureConfiguration(repo));
        result->setProperty("groups", groupInventory(library));
        result->setProperty("oscillatorPhaseGroupId", LayerGroups::GroupOscPhase);
        result->setProperty("wavePitchGroupId", LayerGroups::GroupWavePitch);
        result->setProperty("loadSettings", loadSettings(settings));
        result->setProperty("source", sourceState(repo, initialControllerDefined));
        result->setProperty("samples", sampleInventory(repo.get<Multisample>("Multisample")));
        result->setProperty("guideCount", guides.size());
        result->setProperty("guideFills", static_cast<juce::int64>(guides.preparationCount()));
        result->setProperty("guideBakes", static_cast<juce::int64>(guides.waveformPreparationCount()));
        result->setProperty("redFeedback", double(feedback.red.value));
        result->setProperty("blueFeedback", double(feedback.blue.value));
        result->setProperty("irDesiredEnabled", ir.willBeEnabled());
        result->setProperty("irAppliedEnabled", ir.isEnabled());
        result->setProperty("irAudioLength", ir.getImpulseLength());
        result->setProperty("irGraphicLength", ir.getGraphicImpulse().size());
        result->setProperty("mainPanelShowing", main.isShowing());
        result->setProperty("mainPanelHasPeer", main.getPeer() != nullptr);
        return PresetJson::toVar(result);
    }

    Journal::Journal(const juce::File& directory) :
            directory      (directory)
        ,   previousLogger (juce::Logger::getCurrentLogger()) {
        REQUIRE_FALSE(directory.exists());
        REQUIRE(directory.createDirectory().wasOk());
        events = directory.getChildFile("events.jsonl").createOutputStream();
        runtimeLog = directory.getChildFile("runtime.log").createOutputStream();
        REQUIRE(events != nullptr);
        REQUIRE(runtimeLog != nullptr);
        REQUIRE(events->openedOk());
        REQUIRE(runtimeLog->openedOk());
        juce::Logger::setCurrentLogger(this);
    }

    Journal::~Journal() {
        juce::Logger::setCurrentLogger(previousLogger);
    }

    void Journal::setScope(const juce::String& nextScope) {
        scope = nextScope;
    }

    void Journal::mark(const juce::String& phase) {
        phaseMarker(phase.toRawUTF8());
        event("marker", phase);
    }

    void Journal::event(const juce::String& name, const juce::var& data) {
        auto entry = PresetJson::object();
        entry->setProperty("scope", scope);
        entry->setProperty("event", name);
        entry->setProperty("data", data);
        REQUIRE(events->writeText(juce::JSON::toString(PresetJson::toVar(entry), true) + "\n", false, false, nullptr));
        events->flush();
    }

    void Journal::snapshot(const juce::String& name, const juce::var& value) {
        const auto filename = (scope + "-" + name).replaceCharacter('/', '-') + ".json";
        const auto file = directory.getChildFile(filename);
        REQUIRE_FALSE(file.exists());
        REQUIRE(file.replaceWithText(juce::JSON::toString(value)));
        snapshots.add(filename);
        event("snapshot", filename);
    }

    void Journal::finish(double sampleRate, bool includeAudio, int initialHostDispatchMs) {
        auto result = PresetJson::object();
        result->setProperty("format", "CyclePresetPreparationProof");
        result->setProperty("schemaVersion", 1);
        result->setProperty("sampleRate", sampleRate);
        result->setProperty("includeAudio", includeAudio);
        result->setProperty("blockSize", RealSourceTestSupport::blockSize);
        result->setProperty("traceBlocks", RealSourceTestSupport::traceBlocks);
        result->setProperty("traceRandomSeed", RealSourceTestSupport::randomSeed);
        result->setProperty("initialModWheel", RealSourceTestSupport::initialModWheel);
        result->setProperty("initialHostDispatchMs", initialHostDispatchMs);
        result->setProperty("meshDiagnosticsEnabled", MeshOperationDiagnostics::enabled());
        result->setProperty("snapshots", juce::var(snapshots));
        result->setProperty("complete", true);
        {
            const juce::ScopedLock lock(logLock);
            result->setProperty("runtimeAssertionLines", assertionLines);
        }
        snapshot("complete", PresetJson::toVar(result));
    }

    void Journal::logMessage(const juce::String& message) {
        {
            const juce::ScopedLock lock(logLock);
            if (message.containsIgnoreCase("Assertion failure")) {
                ++assertionLines;
            }
            runtimeLog->writeText(message + "\n", false, false, nullptr);
            runtimeLog->flush();
        }
        // Forward to the public debug sink, not another logger's protected callback or the global dispatcher.
        juce::Logger::outputDebugString(message);
    }

    XlibThreading::XlibThreading(Journal& journal) {
      #if JUCE_LINUX
        REQUIRE(juce::MessageManager::getInstanceWithoutCreating() == nullptr);
        REQUIRE_FALSE(juce::JUCEApplicationBase::isStandaloneApp());
        journal.mark("host/xlib-threading-begin");
        REQUIRE(library.open("libX11.so.6"));
        using InitThreads = int (*)();
        const auto initialiseThreads = reinterpret_cast<InitThreads>(library.getFunction("XInitThreads"));
        REQUIRE(initialiseThreads != nullptr);
        const int result = initialiseThreads();
        journal.event("host/xlib-threading-result", result);
        REQUIRE(result != 0);
        journal.mark("host/xlib-threading-ready");
      #else
        juce::ignoreUnused(journal);
      #endif
    }

    Observers::Observers(SingletonRepo& repo, Journal& journal) :
            repo     (repo)
        ,   journal  (journal)
        ,   document (repo.get<Document>("Document")) {
        meshes = repo.get<MeshLibrary>("MeshLibrary").subscribe(*this);
        effects = repo.get<CycleEffectsDocument>("CycleEffectsDocument").subscribe(*this);
        envelopes = repo.get<CycleMeshDocument>("CycleMeshDocument").subscribe(*this);
        document.addListener(this);
    }

    Observers::~Observers() {
        document.removeListener(this);
    }

    void Observers::documentAboutToLoad() {
        ++started;
        journal.event("document/about-to-load");
        journal.snapshot("document-before-sections", captureState(repo, true));
    }

    void Observers::documentHasLoaded() {
        ++completed;
        journal.event("document/loaded");
        journal.snapshot("document-complete", captureState(repo, true));
    }

    void Observers::layerGroupAdded(int group) {
        journal.event("mesh/group-restored", group);
    }

    void Observers::layerChanged(int group, int index) {
        auto result = PresetJson::object();
        result->setProperty("group", group);
        result->setProperty("index", index);
        result->setProperty("sources", dependencies(repo.get<MeshLibrary>("MeshLibrary").getLayerGroup(group)));
        journal.event("mesh/layer-changed", PresetJson::toVar(result));
    }

    void Observers::effectiveMeshChanged(int group, Mesh* mesh) {
        auto result = PresetJson::object();
        result->setProperty("group", group);
        result->setProperty("meshPresent", mesh != nullptr);
        journal.event("mesh/effective-mesh-changed", PresetJson::toVar(result));
    }

    void Observers::effectRestored(const Effect* effect, CycleEffectsDocument::Format format, bool accepted) {
        auto result = PresetJson::object();
        result->setProperty("format", format == CycleEffectsDocument::Format::JSON ? "json" : "xml");
        result->setProperty("accepted", accepted);
        // The legacy name accessor is non-const even though this only observes the effect's identity.
        result->setProperty("effect", const_cast<Effect*>(effect)->getName());
        journal.event("effects/restored", PresetJson::toVar(result));
    }

    void Observers::envelopesRestored() {
        const auto& guides = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        auto result = PresetJson::object();
        result->setProperty("guideFills", static_cast<juce::int64>(guides.preparationCount()));
        result->setProperty("guideBakes", static_cast<juce::int64>(guides.waveformPreparationCount()));
        journal.event("envelopes/restored", PresetJson::toVar(result));
    }
}
