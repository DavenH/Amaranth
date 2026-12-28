#pragma once

#include <array>
#include <atomic>
#include <cstdint>

#include <App/Doc/ParameterValueCodec.h>

// The legacy Waveshaper codec is distinct from the direct-effect codec: flags
// precede knob restoration, and missing JSON knobs report failure after flags apply.
class WaveshaperState : public ParameterValueCodec::Values {
public:
    static constexpr int parameterSize = 2;

    struct Snapshot : public ParameterValueCodec::Values {
        int parameterCount() const override { return parameterSize; }
        double parameterValue(int index) const override;
        juce::var writeJSON() const;
        void writeXML(juce::XmlElement* registry) const;

        std::array<double, parameterSize> commands { 0.5, 0.5 };
        bool enabled {};
        int oversampleFactor { 1 };
        std::uint64_t revision {};
    };

    class Sink {
    public:
        virtual ~Sink() = default;
        virtual bool applyParameter(int index, double value, bool doFurtherUpdate) = 0;
        virtual void applyOversampleFactor(int factor) = 0;
    };

    WaveshaperState(Sink& sink, juce::CriticalSection& commandLock);

    // Composition-time binding only; the supplied lock outlives this owner.
    void bindCommandLock(juce::CriticalSection& lock);
    bool setParameter(int index, double value, bool doFurtherUpdate = true);
    bool setEnabled(bool value);
    bool setOversampleFactor(int factor);
    bool isEnabled() const;
    int oversampleFactor() const;
    int parameterCount() const override { return parameterSize; }
    double parameterValue(int index) const override;
    double commandValue(int index) const;
    static double resetValue(int index);
    std::uint64_t revision() const;
    Snapshot snapshot() const;

    juce::var writeJSON() const;
    bool readJSON(const juce::var& object);
    void writeXML(juce::XmlElement* registry) const;
    bool readXML(const juce::XmlElement* registry);

private:
    class RestoreTarget;

    Sink& sink;
    juce::CriticalSection* commandLock;
    mutable juce::CriticalSection stateMutex;
    Snapshot values;
    std::atomic<bool> enabled { false };
};
