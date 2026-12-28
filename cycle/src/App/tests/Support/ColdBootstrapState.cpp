#include <algorithm>
#include <vector>

#include <App/AppConstants.h>
#include <App/Doc/Document.h>
#include <App/Doc/Savable.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>

#include "ColdBootstrapState.h"
#include "EnvelopeConstructionObservations.h"
#include "../../../Audio/GuideCurveRuntime.h"
#include "../../../Audio/ModulationService.h"
#include "../../../Audio/SynthAudioSource.h"

namespace ColdBootstrapProof {
    namespace {
        // Protected member pointers permit observation of the real base objects;
        // no downcast, replacement object, or production introspection API is needed.
        struct ConstantsView : AppConstants {
            static juce::var capture(const AppConstants& constants) {
                const auto& values = constants.*(&ConstantsView::values);
                std::vector<int> keys;
                for (const auto& entry : values) {
                    keys.push_back(entry.first);
                }
                std::sort(keys.begin(), keys.end());
                juce::Array<juce::var> result;
                for (int key : keys) {
                    auto item = PresetJson::object();
                    item->setProperty("key", key);
                    const auto& value = values.at(key);
                    item->setProperty("type", static_cast<int>(value.index()));
                    std::visit([&item](const auto& field) { item->setProperty("value", field); }, value);
                    result.add(PresetJson::toVar(item));
                }
                return result;
            }
        };

        struct SettingsView : Settings {
            template<typename Map>
            static juce::var settings(const Map& values) {
                juce::Array<juce::var> result;
                for (const auto& entry : values) {
                    auto item = PresetJson::object();
                    item->setProperty("id", entry.first);
                    item->setProperty("key", entry.second.key);
                    item->setProperty("value", entry.second.value);
                    if (entry.second.missingValue.has_value()) {
                        item->setProperty("missingValue", *entry.second.missingValue);
                    }
                    result.add(PresetJson::toVar(item));
                }
                return result;
            }

            static juce::var capture(const Settings& source) {
                auto result = PresetJson::object();
                result->setProperty("global", settings(source.*(&SettingsView::globalSettingsMap)));
                result->setProperty("document", settings(source.*(&SettingsView::documentSettingsMap)));
                result->setProperty("propertiesPath", source.*(&SettingsView::propertiesPath));
                return PresetJson::toVar(result);
            }
        };

        struct RepositoryView : SingletonRepo {
            static juce::var capture(SingletonRepo& source) {
                auto result = PresetJson::object();
                juce::Array<juce::var> initialized;
                for (auto* object : source.*(&RepositoryView::objects)) {
                    initialized.add(juce::Array<juce::var> { object->getName(), object->getInitOrder() });
                }
                juce::Array<juce::var> savables;
                for (auto* object : source.*(&RepositoryView::saveSources)) {
                    auto* accessor = dynamic_cast<SingletonAccessor*>(object);
                    savables.add(accessor != nullptr ? accessor->getName() : juce::String("non-accessor"));
                }
                result->setProperty("initializationOrder", initialized);
                result->setProperty("savableOrder", savables);
                return PresetJson::toVar(result);
            }
        };

        juce::var meshes(MeshLibrary& library) {
            EnvelopeConstructionProof::Identities identities;
            identities.refresh(library);
            juce::Array<juce::var> result;
            for (int index = 0; index < library.getNumGroups(); ++index) {
                const auto& group = library.getLayerGroup(index);
                auto item = PresetJson::object();
                item->setProperty("id", index);
                item->setProperty("type", group.meshType);
                item->setProperty("current", group.current);
                juce::Array<juce::var> layers;
                for (const auto& layer : group.layers) {
                    auto state = PresetJson::object();
                    state->setProperty("mesh", EnvelopeConstructionProof::meshState(layer.mesh, identities));
                    state->setProperty("properties", layer.props != nullptr ? layer.props->writeJSON() : juce::var());
                    state->setProperty("envelopeProperties", dynamic_cast<MeshLibrary::EnvProps*>(layer.props) != nullptr);
                    layers.add(PresetJson::toVar(state));
                }
                item->setProperty("layers", layers);
                result.add(PresetJson::toVar(item));
            }
            return result;
        }

        juce::var sourceState(SingletonRepo& repo) {
            auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
            auto& hub = repo.get<AudioHub>("AudioHub");
            auto result = PresetJson::object();
            result->setProperty("seedSalt", source.getVoiceSeedSalt());
            result->setProperty("voices", source.synth.getNumVoices());
            result->setProperty("sounds", source.synth.getNumSounds());
            result->setProperty("processorAttached", hub.getAudioSourceProcessor() != nullptr);
            result->setProperty("rate", hub.getSampleRate());
            result->setProperty("block", hub.getBufferSize());
            result->setProperty("gain", double(source.getOutputGain()));
            result->setProperty("length", double(source.getVoiceLengthSeconds()));
            result->setProperty("unisonAudioOrder", source.getUnison().getOrder(true));
            result->setProperty("unisonGraphicOrder", source.getUnison().getOrder(false));
            juce::Array<juce::var> bindings;
            bindings.add(&source.getDelay() == &repo.get<CycDelay>("Delay"));
            bindings.add(&source.getUnison() == &repo.get<Unison>("Unison"));
            bindings.add(&source.getReverb() == &repo.get<ReverbEffect>("ReverbEffect"));
            bindings.add(&source.getEqualizer() == &repo.get<Equalizer>("Equalizer"));
            bindings.add(&source.getIrModeller() == &repo.get<IrModeller>("IrModeller"));
            bindings.add(&source.getWaveshaper() == &repo.get<Waveshaper>("Waveshaper"));
            result->setProperty("effectBindings", bindings);
            result->setProperty("guideProvider", repo.getGuideCurveProviderPtr() == &repo.get<GuideCurveRuntime>("GuideCurveRuntime"));
            result->setProperty("irAppliedEnabled", source.getIrModeller().isEnabled());
            result->setProperty("irDesiredEnabled", source.getIrModeller().willBeEnabled());
            result->setProperty("irAudioLength", source.getIrModeller().getImpulseLength());
            result->setProperty("irGraphicLength", source.getIrModeller().getGraphicImpulse().size());
            return PresetJson::toVar(result);
        }
    }

    juce::var capture(SingletonRepo& repo) {
        auto result = PresetJson::object();
        result->setProperty("constants", ConstantsView::capture(repo.get<AppConstants>("AppConstants")));
        result->setProperty("settings", SettingsView::capture(repo.get<Settings>("Settings")));
        result->setProperty("repository", RepositoryView::capture(repo));
        result->setProperty("groups", meshes(repo.get<MeshLibrary>("MeshLibrary")));
        result->setProperty("source", sourceState(repo));
        result->setProperty("preset", repo.get<Document>("Document").exportPresetJSON());
        auto& guides = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        result->setProperty("guideCount", guides.size());
        result->setProperty("guideFills", static_cast<juce::int64>(guides.preparationCount()));
        result->setProperty("guideBakes", static_cast<juce::int64>(guides.waveformPreparationCount()));
        return PresetJson::toVar(result);
    }

    juce::var work() {
        return EnvelopeConstructionProof::operationCounts(MeshOperationDiagnostics::counts());
    }
}
