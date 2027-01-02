#pragma once

#include "JuceHeader.h"

using namespace juce;

class CycleGraphicsUtils;

class ContentComponent  : public Component
{
public:
    ContentComponent(const String& name,
                     const String& instructions,
                     FileBrowserComponent& chooserComponent,
                     const CycleGraphicsUtils& graphics);
    void paint (Graphics& g) override;
    void resized() override;

    FileBrowserComponent& chooserComponent;
    TextButton okButton, cancelButton, newFolderButton;
    Label authorLabel, presetDetails, tagsLabel, packLabel, detailsLabel;

    TextEditor tagsBox, authorBox, packBox, detailsBox;

private:
    const CycleGraphicsUtils& graphics;
    String instructions;
    TextLayout text;
};
