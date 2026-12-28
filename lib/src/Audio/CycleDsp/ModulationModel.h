#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "JuceHeader.h"
#include "ModulationTypes.h"

namespace CycleDsp {
    // The owning service serializes access and binds sinks at quiescent boundaries.
    class ModulationModel : public ModulationIds {
    public:
        using Mapping = ModulationMapping;
        using Utilities = std::array<double, utilityCount>;

        class Sink {
        public:
            virtual ~Sink() = default;
            // Callbacks may read command values, but must not reenter mutations or routing.
            virtual void deliver(float value, int voiceIndex, int rawOutputId, int dimension) = 0;
        };

        struct RouteWork {
            int mappingsVisited {};
            int deliveries {};
            int pruned {};
        };

        struct LoadDiagnostics {
            int invalidOutputs {};
            int invalidMappings {};
        };

        explicit ModulationModel(ModulationLayout layout = {});

        bool setLayout(const ModulationLayout& layout);
        const ModulationLayout& layout() const { return layout_; }
        static ModulationLayout layoutFromPreset(const juce::var& root);

        const juce::Array<int>& inputs() const { return inputs_; }
        const juce::Array<int>& outputs() const { return outputs_; }
        const std::vector<Mapping>& mappings() const { return mappings_; }
        Utilities utilityValues() const { return utilities_; }
        double utilityValue(int index) const;
        static double unitUtilityValue(double command);
        std::uint64_t structureRevision() const { return structureRevision_; }
        LoadDiagnostics loadDiagnostics() const { return loadDiagnostics_; }

        bool initializeDefaults(int blueInput = ModWheel);
        bool addInput(int inputId);
        bool addDestination(int outputId);
        bool layerAdded(int groupId, int layerIndex);
        bool layerRemoved(int groupId, int layerIndex);
        int indexOfMapping(int inputId, int outputId) const;
        int dimensionFor(int inputId, int outputId) const;
        bool canEditCell(int inputId, int outputId) const;
        bool cycleMapping(int inputId, int outputId);
        bool setMapping(int inputId, int outputId, int dimension);
        bool setInteractiveMapping(int inputId, int outputId, int dimension);

        RouteWork route(float value, int inputId, int voiceIndex, Sink& sink);
        RouteWork setUtilityValue(int index, double value, Sink* sink = nullptr);

        juce::var writeJSON() const;
        bool readJSON(const juce::var& object, Sink* sink = nullptr);
        void writeXML(juce::XmlElement* element) const;
        bool readXML(const juce::XmlElement* element);

    private:
        bool addDestinationWithBlue(int outputId, int blueInput);
        bool assignMapping(int inputId, int outputId, int dimension);
        bool replaceStructure(juce::Array<int> inputs, juce::Array<int> outputs,
                              std::vector<Mapping> mappings);
        void acceptOutput(juce::Array<int>& outputs, int outputId);
        void acceptMapping(std::vector<Mapping>& mappings, const Mapping& mapping);
        bool finishLoad();
        void readUtilities(const juce::var& object, Sink* sink);

        ModulationLayout layout_;
        juce::Array<int> inputs_;
        juce::Array<int> outputs_;
        std::vector<Mapping> mappings_;
        Utilities utilities_ {};
        std::uint64_t structureRevision_ {};
        LoadDiagnostics loadDiagnostics_;
    };
}
