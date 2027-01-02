#include "Processor.h"
#include "../sdk/sample-editor/ISampleEditor.h"

namespace Inlay {

namespace {

class Service final : public Steinberg::U::Implements<Steinberg::U::Directly<Amaranth::ISampleEditor>> {
public:
    explicit Service(Processor& owner) : processor(&owner) {}

    Steinberg::tresult PLUGIN_API stage(const char* path, Steinberg::int32 start, Steinberg::int32 end) override {
        if (!processor || !path || start < 0 || end < start || !juce::MessageManager::getInstance()->isThisTheMessageThread()) {
            return Steinberg::kInvalidArgument;
        }
        const auto file = juce::String::fromUTF8(path);
        return juce::File::isAbsolutePath(file) && processor->stage(file, { start, end })
                ? Steinberg::kResultOk : Steinberg::kResultFalse;
    }

    void PLUGIN_API setLight(Steinberg::TBool light) override {
        if (processor && juce::MessageManager::getInstance()->isThisTheMessageThread()) {
            processor->setLight(light != 0);
        }
    }

private:
    juce::WeakReference<Processor> processor;
};

}

int32_t Processor::queryIAudioProcessor(const Steinberg::TUID id, void** out) {
    if (!out || !Steinberg::FUnknownPrivate::iidEqual(id, Amaranth::ISampleEditor::IID::toTUID())) {
        return VST3ClientExtensions::queryIAudioProcessor(id, out);
    }
    *out = static_cast<Amaranth::ISampleEditor*>(new Service(*this));
    return Steinberg::kResultOk;
}

}
