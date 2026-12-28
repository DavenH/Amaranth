#include <limits>
#include <utility>

#include "ModulationModel.h"

namespace CycleDsp {
    ModulationLayout ModulationLayout::forProductVersion(double version) {
        ModulationLayout result;
        result.envelopeDimensions = version >= 2.0 ? 3 : 2;
        return result;
    }

    int ModulationLayout::stride(int groupId) const {
        switch (groupId) {
            case GroupVolume:
            case GroupPitch:
            case GroupScratch:
                return envelopeDimensions > 0 ? envelopeDimensions : 0;
            case GroupTime:
            case GroupSpect:
            case GroupPhase:
                return 3;
            default:
                return 0;
        }
    }

    int ModulationLayout::encode(int groupId, int layerIndex) const {
        int base = -1;
        switch (groupId) {
            case GroupVolume:  base = VolEnvId;     break;
            case GroupPitch:   base = PitchEnvId;   break;
            case GroupScratch: base = ScratchEnvId; break;
            case GroupTime:    base = TimeSurfId;   break;
            case GroupSpect:   base = HarmMagId;    break;
            case GroupPhase:   base = HarmPhsId;    break;
            default:                               break;
        }
        const int step = stride(groupId);
        if (base < 0 || layerIndex < 0 || step <= 0
            || layerIndex > (std::numeric_limits<int>::max() - base) / step) {
            return -1;
        }
        return base + layerIndex * step;
    }

    ModulationTarget ModulationLayout::decode(int outputId) const {
        int group = -1;
        int base = -1;
        if (outputId >= TimeSurfId && outputId < HarmMagId) {
            group = GroupTime;
            base = TimeSurfId;
        } else if (outputId >= HarmMagId && outputId < HarmPhsId) {
            group = GroupSpect;
            base = HarmMagId;
        } else if (outputId >= HarmPhsId && outputId < VolEnvId) {
            group = GroupPhase;
            base = HarmPhsId;
        } else if (outputId >= VolEnvId && outputId < PitchEnvId) {
            group = GroupVolume;
            base = VolEnvId;
        } else if (outputId >= PitchEnvId && outputId < ScratchEnvId) {
            group = GroupPitch;
            base = PitchEnvId;
        } else if (outputId >= ScratchEnvId && outputId < NextId) {
            group = GroupScratch;
            base = ScratchEnvId;
        }
        const int step = stride(group);
        return step > 0 ? ModulationTarget { group, (outputId - base) / step } : ModulationTarget {};
    }

    bool ModulationLayout::isValidInputId(int inputId) {
        return inputId == VoiceTime || inputId == Velocity || inputId == KeyScale
               || inputId == Aftertouch || inputId >= MidiController;
    }

    bool ModulationLayout::isValidOutputId(int outputId) const {
        const auto target = decode(outputId);
        return target.isNotNull() && target.layerIdx < layerCounts[(size_t) target.groupId];
    }

    bool ModulationLayout::isValidMapping(const ModulationMapping& mapping) const {
        return isValidInputId(mapping.in) && isValidOutputId(mapping.out)
               && mapping.dim >= NullDim && mapping.dim <= BlueDim;
    }

    bool ModulationLayout::operator==(const ModulationLayout& other) const {
        return layerCounts == other.layerCounts && envelopeDimensions == other.envelopeDimensions;
    }

    ModulationModel::ModulationModel(ModulationLayout layout) :
            layout_(layout) {
    }

    bool ModulationModel::setLayout(const ModulationLayout& layout) {
        if (layout_ == layout) {
            return false;
        }
        layout_ = layout;
        ++structureRevision_;
        return true;
    }

    bool ModulationModel::replaceStructure(juce::Array<int> inputs, juce::Array<int> outputs,
                                           std::vector<Mapping> mappings) {
        if (inputs_ == inputs && outputs_ == outputs && mappings_ == mappings) {
            return false;
        }
        inputs_.swapWith(inputs);
        outputs_.swapWith(outputs);
        mappings_.swap(mappings);
        ++structureRevision_;
        return true;
    }

    bool ModulationModel::initializeDefaults(int blueInput) {
        ModulationModel defaults(layout_);
        const int groups[] = { GroupTime, GroupSpect, GroupPhase, GroupVolume, GroupPitch, GroupScratch };
        for (int group : groups) {
            for (int layer = 0; layer < layout_.layerCounts[(size_t) group]; ++layer) {
                defaults.addDestinationWithBlue(layout_.encode(group, layer), blueInput);
            }
        }
        for (int input : { VoiceTime, Velocity, KeyScale, ModWheel, Aftertouch }) {
            defaults.addInput(input);
        }
        return replaceStructure(std::move(defaults.inputs_), std::move(defaults.outputs_),
                                std::move(defaults.mappings_));
    }

    bool ModulationModel::addInput(int inputId) {
        if (inputs_.contains(inputId)) {
            return false;
        }
        inputs_.add(inputId);
        ++structureRevision_;
        return true;
    }

    bool ModulationModel::addDestinationWithBlue(int outputId, int blueInput) {
        if (outputs_.contains(outputId)) {
            return false;
        }
        outputs_.add(outputId);
        if (outputId < VolEnvId) {
            mappings_.push_back({ VoiceTime, outputId, YellowDim });
        }
        mappings_.push_back({ KeyScale, outputId, RedDim });
        mappings_.push_back({ blueInput, outputId, BlueDim });
        ++structureRevision_;
        return true;
    }

    bool ModulationModel::addDestination(int outputId) {
        return addDestinationWithBlue(outputId, ModWheel);
    }

    bool ModulationModel::layerAdded(int groupId, int layerIndex) {
        const int output = layout_.encode(groupId, layerIndex);
        return output >= 0 && addDestination(output);
    }

    bool ModulationModel::layerRemoved(int groupId, int layerIndex) {
        const int output = layout_.encode(groupId, layerIndex);
        const int index = outputs_.indexOf(output);
        if (output < 0 || index < 0) {
            return false;
        }
        outputs_.remove(index);
        for (int mapping = (int) mappings_.size() - 1; mapping >= 0; --mapping) {
            if (mappings_[(size_t) mapping].out == output) {
                mappings_.erase(mappings_.begin() + mapping);
            }
        }
        ++structureRevision_;
        return true;
    }

    int ModulationModel::indexOfMapping(int inputId, int outputId) const {
        if (outputId != SetAllId) {
            for (size_t index = 0; index < mappings_.size(); ++index) {
                const auto& mapping = mappings_[index];
                if (mapping.in == inputId && mapping.out == outputId) {
                    return (int) index;
                }
            }
        }
        return -1;
    }

    int ModulationModel::dimensionFor(int inputId, int outputId) const {
        const int index = indexOfMapping(inputId, outputId);
        return index >= 0 ? mappings_[(size_t) index].dim : NullDim;
    }

    bool ModulationModel::canEditCell(int inputId, int outputId) const {
        return dimensionFor(inputId, outputId) != YellowDim
               && !(inputId == VoiceTime && outputId >= VolEnvId);
    }

    bool ModulationModel::cycleMapping(int inputId, int outputId) {
        if (!canEditCell(inputId, outputId)) {
            return false;
        }
        const int oldDimension = dimensionFor(inputId, outputId);
        const int dimension = oldDimension == NullDim ? RedDim : oldDimension + 1;
        return assignMapping(inputId, outputId, dimension > BlueDim ? NullDim : dimension);
    }

    bool ModulationModel::setMapping(int inputId, int outputId, int dimension) {
        if (dimension == YellowDim || dimensionFor(inputId, outputId) == dimension) {
            return false;
        }
        return assignMapping(inputId, outputId, dimension);
    }

    bool ModulationModel::setInteractiveMapping(int inputId, int outputId, int dimension) {
        return canEditCell(inputId, outputId) && setMapping(inputId, outputId, dimension);
    }

    bool ModulationModel::assignMapping(int inputId, int outputId, int dimension) {
        int index = indexOfMapping(inputId, outputId);
        if (index >= 0 && dimension == NullDim) {
            mappings_.erase(mappings_.begin() + index);
        } else {
            if (index < 0) {
                mappings_.push_back({ inputId, outputId, dimension });
                index = (int) mappings_.size() - 1;
            }
            mappings_[(size_t) index].dim = dimension;
            for (int other = (int) mappings_.size() - 1; other >= 0; --other) {
                const auto& candidate = mappings_[(size_t) other];
                if (other != index && candidate.out == outputId && candidate.dim == dimension) {
                    mappings_.erase(mappings_.begin() + other);
                }
            }
        }
        ++structureRevision_;
        return true;
    }

    ModulationModel::RouteWork ModulationModel::route(float value, int inputId, int voiceIndex, Sink& sink) {
        RouteWork work;
        size_t retained = 0;
        for (size_t index = 0; index < mappings_.size(); ++index) {
            const Mapping mapping = mappings_[index];
            ++work.mappingsVisited;
            if (!layout_.isValidMapping(mapping)) {
                ++work.pruned;
                continue;
            }
            if (retained != index) {
                mappings_[retained] = mapping;
            }
            ++retained;
            if (mapping.in == inputId) {
                sink.deliver(value, voiceIndex, mapping.out, mapping.dim);
                ++work.deliveries;
            }
        }
        if (work.pruned > 0) {
            // Shrinking the logical size retains storage even when almost every route was invalid.
            mappings_.resize(retained);
            ++structureRevision_;
        }
        return work;
    }

    double ModulationModel::unitUtilityValue(double command) {
        // NaN has no normalized representation; raw commands remain untouched.
        return command >= 0.0 ? juce::jmin(1.0, command) : 0.0;
    }

    double ModulationModel::utilityValue(int index) const {
        return juce::isPositiveAndBelow(index, utilityCount) ? utilities_[(size_t) index] : 0.0;
    }

    ModulationModel::RouteWork ModulationModel::setUtilityValue(int index, double value, Sink* sink) {
        if (!juce::isPositiveAndBelow(index, utilityCount)) {
            return {};
        }
        utilities_[(size_t) index] = value;
        return sink != nullptr ? route((float) value, Utility + index, -1, *sink) : RouteWork {};
    }
}
