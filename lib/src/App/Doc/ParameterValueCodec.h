#pragma once

#include "JuceHeader.h"

namespace ParameterValueCodec {
    class Values {
    public:
        virtual ~Values() = default;
        virtual int parameterCount() const = 0;
        virtual double parameterValue(int index) const = 0;
    };

    class Target : public Values {
    public:
        virtual void restoreParameter(int index, double value) = 0;
        virtual void finishedRestoringParameters() = 0;
    };

    // JSON is positional; XML retains stored order, explicit indices and duplicates.
    bool readJSON(const juce::var& json, Target& target);
    juce::var writeJSON(const Values& values);
    bool readXML(const juce::XmlElement& effect, Target& target);
    void writeXML(juce::XmlElement& effect, const Values& values);
}
