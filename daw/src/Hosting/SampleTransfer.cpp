#include <pluginterfaces/vst/ivstcomponent.h>

#include "Hosting/SampleTransfer.h"
#include "../../../sdk/sample-editor/ISampleEditor.h"

namespace Daw {

using namespace juce;

namespace {

struct SampleEditor final : ExtensionsVisitor {
    explicit SampleEditor(AudioPluginInstance& processor) {
        processor.getExtensions(*this);
    }

    void visitVST3Client(const VST3Client& client) override {
        target = Steinberg::U::cast<Amaranth::ISampleEditor>(client.getIComponentPtr());
    }

    Steinberg::IPtr<Amaranth::ISampleEditor> target;
};

}

bool supportsSampleImport(AudioPluginInstance& processor) {
    return SampleEditor(processor).target != nullptr;
}

bool stageSample(AudioPluginInstance& processor, const File& file, Range<int> range) {
    const SampleEditor editor(processor);
    return editor.target && editor.target->stage(file.getFullPathName().toRawUTF8(),
            range.getStart(), range.getEnd()) == Steinberg::kResultOk;
}

void setSampleEditorTheme(AudioPluginInstance& processor, bool light) {
    if (const SampleEditor editor(processor); editor.target) {
        editor.target->setLight(light);
    }
}

}
