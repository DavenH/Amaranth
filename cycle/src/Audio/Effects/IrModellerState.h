#pragma once

#include <array>
#include <atomic>
#include <cstdint>

#include <App/Doc/ParameterValueCodec.h>

class IrModeller;

class IrModellerState : public ParameterValueCodec::Values {
public:
    enum Parameter { Length, Postamp, Highpass, parameterSize };

    struct Change {
        bool accepted {};
        bool targetChanged {};
        bool dspSignificant {};
    };

    struct Snapshot : public ParameterValueCodec::Values {
        Snapshot();
        int parameterCount() const override { return parameterSize; }
        double parameterValue(int index) const override;
        juce::var writeJSON() const;
        void writeXML(juce::XmlElement* registry) const;

        std::array<double, parameterSize> commands;
        bool enabled {};
        bool waveLoaded {};
        juce::String wavePath;
        std::uint64_t revision {};
    };

    class Sink {
    public:
        virtual ~Sink() = default;
        virtual bool applyParameter(int index, double value, bool doFurtherUpdate) = 0;
        virtual int restoreWaveFile(const juce::String& path) = 0;
    };

    IrModellerState(Sink& sink, juce::CriticalSection& commandLock);
    void bindCommandLock(juce::CriticalSection& lock);
    Change setParameter(int index, double value, bool doFurtherUpdate = true);
    bool setEnabled(bool value);
    void setWavePath(const juce::String& path);
    bool desiredEnabled() const;
    bool isWaveLoaded() const;
    int parameterCount() const override { return parameterSize; }
    double parameterValue(int index) const override;
    double commandValue(int index) const;
    static double resetValue(int index);
    Snapshot snapshot() const;

    juce::var writeJSON() const;
    bool readJSON(const juce::var& object);
    void writeXML(juce::XmlElement* registry) const;
    bool readXML(const juce::XmlElement* registry);

private:
    friend class IrModeller;
    class RestoreTarget;
    void setWaveLoaded(bool loaded);

    Sink& sink;
    juce::CriticalSection* commandLock;
    mutable juce::CriticalSection stateMutex;
    Snapshot values;
    std::atomic<bool> enabled { false };
    std::atomic<bool> waveLoaded { false };
};
