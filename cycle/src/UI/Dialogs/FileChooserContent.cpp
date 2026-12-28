#include "FileChooserContent.h"
#include "FileChooser.h"

#include <Definitions.h>
#include <UI/Presentation/FileBrowserPresentation.h>

ContentComponent::ContentComponent (const String& name,
                                    const String& instructions_,
                                    FileBrowserComponent& chooserComponent_)
    : 	Component (name)
    ,	chooserComponent(chooserComponent_)
    ,	okButton 		(chooserComponent_.getActionVerb())
    ,	cancelButton 	("Cancel")
    ,	newFolderButton ("New Folder")
    ,	presetDetails	({}, "Preset Details")
    ,	authorLabel		({}, "Author")
    ,	tagsLabel		({}, "Tags")
    , 	packLabel		({}, "Pack")
    , 	detailsLabel	({}, "Comments")
    , 	instructions 	(instructions_) {
    addAndMakeVisible(&chooserComponent);
    addAndMakeVisible(&okButton);
    addAndMakeVisible(&cancelButton);
    cancelButton.addShortcut (KeyPress(KeyPress::escapeKey));

    const auto style = PresetFileChooserPresentation::style();
    tagsBox.setTextToShowWhenEmpty("(comma separated)", style.placeholder);

    TextEditor* editors[] = { &tagsBox, &authorBox, &packBox };
    Label* labels[] = { &tagsLabel, &authorLabel, &packLabel };

    for(int i = 0; i < numElementsInArray(editors); ++i) {
        addAndMakeVisible(editors[i]);
        editors[i]->setMultiLine(false);
        editors[i]->setSelectAllWhenFocused(true);
        editors[i]->setReadOnly(false);
        editors[i]->setColour(TextEditor::backgroundColourId, style.editorBackground);
        editors[i]->setColour(TextEditor::textColourId, style.text);
        editors[i]->setColour(TextEditor::outlineColourId, style.outline);
        editors[i]->setColour(TextEditor::focusedOutlineColourId, style.focusOutline);

        labels[i]->setColour(Label::textColourId, style.text);
        labels[i]->setFont(FileBrowserPresentation::labelFont());
        labels[i]->setBorderSize(FileBrowserPresentation::labelBorder());
        addAndMakeVisible(labels[i]);
    }

    presetDetails.setJustificationType(Justification::centred);
    presetDetails.setFont(FontOptions(style.titleHeight, Font::bold));
    presetDetails.setColour(Label::textColourId, style.title);
    addAndMakeVisible(&presetDetails);

    addChildComponent(&newFolderButton);
    setInterceptsMouseClicks (false, true);
}

void ContentComponent::paint (Graphics& g) {
    PresetFileChooserPresentation::paintBackground(g, frame, text,
            getLookAndFeel().findColour(FileChooserDialog::titleTextColourId));
}

void ContentComponent::resized() {
    text.createLayout (getLookAndFeel().createFileChooserHeaderText (getName(), instructions), getWidth() - 12.0f);
    frame = PresetFileChooserPresentation::frame(getWidth(), getHeight(), text.getHeight());
    chooserComponent.setBounds(frame.browser);
    presetDetails.setBounds(frame.detailsTitle);
    TextEditor* editors[] = { &tagsBox, &authorBox, &packBox, &detailsBox };
    for (std::size_t index = 0; index < frame.editors.size(); ++index) {
        editors[index]->setBounds(frame.editors[index]);
    }
    Label* labels[] { &tagsLabel, &authorLabel, &packLabel };
    for (std::size_t index = 0; index < frame.labels.size(); ++index) {
        labels[index]->setBounds(frame.labels[index]);
    }
    cancelButton.setBounds(frame.cancel);
    okButton.setBounds(frame.accept);
    newFolderButton.setBounds(frame.newFolder);
}
