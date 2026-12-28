#include <cmath>
#include <cstring>
#include <exception>
#include <stdexcept>

#include "HostingProcessor.h"
#include "HostingEditor.h"
#include "QtRuntime.h"

HostingProcessor::HostingProcessor() :
        AudioProcessor(BusesProperties()
                .withInput("Input", juce::AudioChannelSet::stereo(), true)
                .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {
    gain = new juce::AudioParameterFloat(juce::ParameterID("gain", 1), "Gain", 0.0f, 1.0f, 0.5f);
    addParameter(gain);
}

HostingProcessor::~HostingProcessor() {
    if (runtime != nullptr) {
        // The JUCE fallback message thread is not necessarily Qt's GUI thread.
        const juce::MessageManagerLock lock;
        jassert(runtime->isOnGuiThread());
        runtime.reset();
    }
}

bool HostingProcessor::isBusesLayoutSupported(const BusesLayout& layout) const {
    return layout.getMainInputChannelSet() == layout.getMainOutputChannelSet()
            && (layout.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
                    || layout.getMainOutputChannelSet() == juce::AudioChannelSet::mono());
}

void HostingProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    const juce::ScopedNoDenormals noDenormals;
    buffer.applyGain(gain->get());
}

juce::AudioProcessorEditor* HostingProcessor::createEditor() {
    try {
        if (runtime == nullptr) {
            runtime = QtRuntime::acquire();
        }
        if (!runtime->isOnGuiThread()) {
            throw std::runtime_error("Qt editor creation requires the actual Qt GUI thread");
        }
        return new HostingEditor(*this, runtime);
    } catch (const std::exception& error) {
        juce::Logger::writeToLog(juce::String("Qt hosting editor failed: ") + error.what());
        return nullptr;
    }
}

void HostingProcessor::getStateInformation(juce::MemoryBlock& data) {
    data.setSize(sizeof(float));
    const float value = gain->get();
    std::memcpy(data.getData(), &value, sizeof(value));
}

void HostingProcessor::setStateInformation(const void* data, int size) {
    if (size == sizeof(float)) {
        float value = 0.0f;
        std::memcpy(&value, data, sizeof(value));
        if (std::isfinite(value)) {
            *gain = juce::jlimit(0.0f, 1.0f, value);
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new HostingProcessor;
}
