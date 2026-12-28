#include "HostingEditor.h"
#include "HostingProcessor.h"
#include "QtNativeView.h"
#include "QtRuntime.h"

HostingEditor::HostingEditor(HostingProcessor& processor, std::shared_ptr<QtRuntime> sharedRuntime) :
        AudioProcessorEditor(processor)
    ,   runtime(std::move(sharedRuntime))
    ,   nativeView(std::make_unique<QtNativeView>()) {
    setWantsKeyboardFocus(false);
    addAndMakeVisible(*nativeView);
    setResizable(true, false);
    setResizeLimits(960, 680, 1800, 1200);
    setSize(1200, 800);
}

HostingEditor::~HostingEditor() {
    nativeView.reset();
}

void HostingEditor::resized() {
    nativeView->setBounds(getLocalBounds());
}
