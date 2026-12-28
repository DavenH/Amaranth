#include <utility>

#include "ModulationModel.h"
#include "../../App/Doc/PresetJson.h"

namespace CycleDsp {
    namespace {
        juce::var idArrayJSON(const juce::Array<int>& ids) {
            juce::Array<juce::var> values;
            values.ensureStorageAllocated(ids.size());
            for (int id : ids) {
                values.add(id);
            }
            return juce::var(values);
        }

        void writeIdsXML(juce::XmlElement& matrix, const char* section, const char* tag,
                         const juce::Array<int>& ids) {
            auto* list = matrix.createNewChildElement(section);
            for (int id : ids) {
                list->createNewChildElement(tag)->setAttribute("id", id);
            }
        }
    }

    ModulationLayout ModulationModel::layoutFromPreset(const juce::var& root) {
        const auto preset = PresetJson::property(root, "preset");
        const auto details = PresetJson::property(preset, "details");
        auto layout = ModulationLayout::forProductVersion(
                PresetJson::doubleProperty(details, "productVersion", 1.0));
        const auto library = PresetJson::property(preset, "meshLibrary");
        const auto groupsValue = PresetJson::property(library, "groups");
        if (const auto* groups = groupsValue.getArray()) {
            for (int group = 0; group < (int) layout.layerCounts.size(); ++group) {
                if (layout.stride(group) > 0 && group < groups->size()) {
                    const auto layers = PresetJson::property(groups->getReference(group), "layers");
                    layout.layerCounts[(size_t) group] = layers.isArray() ? layers.getArray()->size() : 0;
                }
            }
        }
        return layout;
    }

    juce::var ModulationModel::writeJSON() const {
        auto json = PresetJson::object();
        juce::Array<juce::var> mappings, utilities;
        for (const auto& mapping : mappings_) {
            auto entry = PresetJson::object();
            entry->setProperty("in", mapping.in);
            entry->setProperty("out", mapping.out);
            entry->setProperty("dim", mapping.dim);
            mappings.add(PresetJson::toVar(entry));
        }
        for (double command : utilities_) {
            utilities.add(unitUtilityValue(command));
        }
        json->setProperty("inputs", idArrayJSON(inputs_));
        json->setProperty("outputs", idArrayJSON(outputs_));
        json->setProperty("mappings", juce::var(mappings));
        json->setProperty("utilities", juce::var(utilities));
        return PresetJson::toVar(json);
    }

    void ModulationModel::acceptOutput(juce::Array<int>& outputs, int outputId) {
        if (layout_.isValidOutputId(outputId)) {
            outputs.add(outputId);
        } else {
            ++loadDiagnostics_.invalidOutputs;
        }
    }

    void ModulationModel::acceptMapping(std::vector<Mapping>& mappings, const Mapping& mapping) {
        if (layout_.isValidMapping(mapping)) {
            mappings.push_back(mapping);
        } else {
            ++loadDiagnostics_.invalidMappings;
        }
    }

    bool ModulationModel::finishLoad() {
        if (inputs_.isEmpty() || outputs_.isEmpty()) {
            initializeDefaults();
            return false;
        }
        return true;
    }

    void ModulationModel::readUtilities(const juce::var& object, Sink* sink) {
        const auto value = PresetJson::property(object, "utilities");
        if (value.isVoid()) {
            for (int index = 0; index < utilityCount; ++index) {
                setUtilityValue(index, 0.0, sink);
            }
        } else if (const auto* utilities = value.getArray()) {
            for (int index = 0; index < juce::jmin(utilityCount, utilities->size()); ++index) {
                const auto& entry = utilities->getReference(index);
                const double command = entry.isObject()
                        ? PresetJson::doubleProperty(entry, "value", utilityValue(index)) : double(entry);
                setUtilityValue(index, command, sink);
            }
        }
    }

    bool ModulationModel::readJSON(const juce::var& object, Sink* sink) {
        loadDiagnostics_ = {};
        const auto* inputs = PresetJson::property(object, "inputs").getArray();
        const auto* outputs = PresetJson::property(object, "outputs").getArray();
        const auto* mappings = PresetJson::property(object, "mappings").getArray();
        if (inputs == nullptr || outputs == nullptr || mappings == nullptr) {
            initializeDefaults();
            return false;
        }
        juce::Array<int> acceptedInputs, acceptedOutputs;
        std::vector<Mapping> acceptedMappings;
        for (const auto& input : *inputs) {
            acceptedInputs.add(int(input));
        }
        for (const auto& output : *outputs) {
            acceptOutput(acceptedOutputs, int(output));
        }
        for (const auto& mapping : *mappings) {
            acceptMapping(acceptedMappings, {
                    PresetJson::intProperty(mapping, "in", -1),
                    PresetJson::intProperty(mapping, "out", -1),
                    PresetJson::intProperty(mapping, "dim", -1) });
        }
        replaceStructure(std::move(acceptedInputs), std::move(acceptedOutputs), std::move(acceptedMappings));
        readUtilities(object, sink);
        return finishLoad();
    }

    void ModulationModel::writeXML(juce::XmlElement* element) const {
        if (element == nullptr) {
            return;
        }
        auto* matrix = element->createNewChildElement("ModMatrix");
        writeIdsXML(*matrix, "Inputs", "input", inputs_);
        writeIdsXML(*matrix, "Outputs", "output", outputs_);
        auto* mappings = matrix->createNewChildElement("Mappings");
        for (const auto& mapping : mappings_) {
            auto* entry = mappings->createNewChildElement("mapping");
            entry->setAttribute("in", mapping.in);
            entry->setAttribute("out", mapping.out);
            entry->setAttribute("dim", mapping.dim);
        }
    }

    bool ModulationModel::readXML(const juce::XmlElement* element) {
        loadDiagnostics_ = {};
        const auto* matrix = element != nullptr ? element->getChildByName("ModMatrix") : nullptr;
        const auto* inputs = matrix != nullptr ? matrix->getChildByName("Inputs") : nullptr;
        const auto* outputs = matrix != nullptr ? matrix->getChildByName("Outputs") : nullptr;
        const auto* mappings = matrix != nullptr ? matrix->getChildByName("Mappings") : nullptr;
        if (inputs == nullptr || outputs == nullptr || mappings == nullptr) {
            initializeDefaults();
            return false;
        }
        juce::Array<int> acceptedInputs, acceptedOutputs;
        std::vector<Mapping> acceptedMappings;
        for (const auto* input : inputs->getChildWithTagNameIterator("input")) {
            acceptedInputs.add(input->getIntAttribute("id", -1));
        }
        for (const auto* output : outputs->getChildWithTagNameIterator("output")) {
            acceptOutput(acceptedOutputs, output->getIntAttribute("id", -1));
        }
        for (const auto* mapping : mappings->getChildWithTagNameIterator("mapping")) {
            acceptMapping(acceptedMappings, { mapping->getIntAttribute("in", -1),
                    mapping->getIntAttribute("out", -1), mapping->getIntAttribute("dim", -1) });
        }
        replaceStructure(std::move(acceptedInputs), std::move(acceptedOutputs), std::move(acceptedMappings));
        return finishLoad();
    }
}
