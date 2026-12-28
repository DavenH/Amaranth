#include "ParameterValueCodec.h"

#include "PresetJson.h"

namespace ParameterValueCodec {
    bool readJSON(const juce::var& json, Target& target) {
        const auto* values = PresetJson::getArray(json);
        if (values == nullptr) {
            return false;
        }

        for (int index = 0; index < juce::jmin(target.parameterCount(), values->size()); ++index) {
            const auto& value = values->getReference(index);
            const double restored = value.isObject()
                    ? PresetJson::doubleProperty(value, "value", target.parameterValue(index))
                    : double(value);
            target.restoreParameter(index, restored);
        }
        target.finishedRestoringParameters();
        return true;
    }

    juce::var writeJSON(const Values& values) {
        juce::Array<juce::var> result;
        for (int index = 0; index < values.parameterCount(); ++index) {
            result.add(values.parameterValue(index));
        }
        return juce::var(result);
    }

    bool readXML(const juce::XmlElement& effect, Target& target) {
        const auto* knobs = effect.getChildByName("Knobs");
        if (knobs == nullptr) {
            return false;
        }

        for (const auto* knob : knobs->getChildWithTagNameIterator("Knob")) {
            const int index = knob->getIntAttribute("number");
            if (!juce::isPositiveAndBelow(index, target.parameterCount())) {
                continue;
            }
            target.restoreParameter(index, knob->getDoubleAttribute("value", target.parameterValue(index)));
        }
        target.finishedRestoringParameters();
        return true;
    }

    void writeXML(juce::XmlElement& effect, const Values& values) {
        auto* knobs = effect.createNewChildElement("Knobs");
        for (int index = 0; index < values.parameterCount(); ++index) {
            auto* knob = knobs->createNewChildElement("Knob");
            knob->setAttribute("value", values.parameterValue(index));
            knob->setAttribute("number", index);
        }
    }
}
