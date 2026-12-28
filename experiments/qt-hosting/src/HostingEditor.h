#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

class HostingProcessor;
class QtNativeView;
class QtRuntime;

class HostingEditor final : public juce::AudioProcessorEditor {
public:
    HostingEditor(HostingProcessor&, std::shared_ptr<QtRuntime>);
    ~HostingEditor() override;
    void resized() override;

private:
    std::shared_ptr<QtRuntime> runtime;
    std::unique_ptr<QtNativeView> nativeView;
};
