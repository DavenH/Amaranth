#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

#include <App/Doc/ParameterValueCodec.h>

// Commands and processing retain the caller's existing audio synchronization.
// The state gate covers commands and bounded snapshot copies, never codecs.
// Audio bypass reads are atomic; DSP sinks retain their existing preparation costs.
class EffectParameterState : private ParameterValueCodec::Values {
public:
    struct Change {
        bool accepted {};
        bool targetChanged {};
        bool dspSignificant {};
    };

    class Snapshot : public ParameterValueCodec::Values {
    public:
        int parameterCount() const override;
        double parameterValue(int index) const override;
        bool isEnabled() const { return enabled; }
        std::uint64_t revision() const { return stateRevision; }

        juce::var writeJSON() const;
        void writeXML(juce::XmlElement& effect) const;

    private:
        friend class EffectParameterState;
        static constexpr size_t capacity = 10;

        explicit Snapshot(int parameterCount);

        int count;
        bool enabled {};
        std::uint64_t stateRevision {};
        std::array<double, capacity> commands {};
    };

    class Sink {
    public:
        virtual ~Sink() = default;
        virtual bool applyParameter(int index, double value, bool doFurtherUpdate) = 0;
        virtual void overrideRestoredParameter(int index, double& value, double productVersion) {}
        virtual void finishedRestoringEffect() {}
    };

    EffectParameterState(Sink& sink, juce::String xmlName, std::vector<double> defaults,
                         std::vector<double> resetDefaults = {});

    int parameterCount() const override;
    double parameterValue(int index) const override;
    double resetValue(int index) const;
    double commandValue(int index) const;
    std::uint64_t revision() const;
    bool isEnabled() const;
    bool setEnabled(bool enabled);
    Change setParameter(int index, double value, bool doFurtherUpdate = true);
    const ParameterValueCodec::Values& valueView() const { return *this; }
    Snapshot snapshot() const;

    juce::var writeJSON() const;
    bool readJSON(const juce::var& object, double productVersion);
    void writeXML(juce::XmlElement* registry) const;
    bool readXML(const juce::XmlElement* registry, double productVersion);

    // Used by the remaining ParameterGroup restoration entry point as well.
    void overrideRestoredValue(int index, double& value, double productVersion) const;
    void finishRestore();

private:
    static double unitValue(double value);

    Sink& sink;
    const juce::String xmlName;
    mutable juce::CriticalSection stateMutex;
    std::vector<double> commands;
    const std::vector<double> resetValues;
    std::atomic<bool> enabled { false };
    std::uint64_t stateRevision {};
};
