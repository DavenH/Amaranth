#include <App/EditWatcher.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/QualitySettingsPresentation.h>

#include "QualityDialog.h"

namespace {

using Control = CycleQualityOptions::Control;
namespace Presentation = QualitySettingsPresentation;

void addChoices(ComboBox& box, Control control) {
    for (const auto& choice : CycleQualityOptions::choices(control)) {
        if (choice.visible) {
            box.addItem(choice.label, choice.item);
        }
    }
}

}

QualityDialog::QualityDialog(SingletonRepo* repo) :
        SingletonAccessor (repo, "QualityDialog")
    ,   options           (*repo)
    ,   qualityTitle      ("", Presentation::audioTitle)
    ,   modulationTitle   ("", Presentation::modulationTitle)
    ,   rltmTitle          ("", Presentation::realtimeLabel)
    ,   rendTitle          ("", Presentation::renderLabel)
    ,   rltmLabel          ("", Presentation::oversamplingLabel)
    ,   paramSmoothLbl    ("", Presentation::smoothingLabel)
    ,   rltmHqLabel        ("", Presentation::resamplingLabel)
    ,   ctrlFreqLbl       ("", Presentation::controlRateLabel) {
    addChoices(rltmOvsp, Control::RealtimeFactor);
    addChoices(rendOvsp, Control::RenderFactor);
    addChoices(ctrlFreqCmbo, Control::ControlOrder);
    addChoices(rltmAlgoCmbo, Control::RealtimeResampling);
    addChoices(rendAlgoCmbo, Control::RenderResampling);

    const std::array<Component*, 14> components { &qualityTitle, &rltmTitle, &rltmOvsp, &rltmAlgoCmbo,
            &rltmHqLabel, &rltmLabel, &rendTitle, &rendOvsp, &rendAlgoCmbo, &modulationTitle,
            &ctrlFreqCmbo, &ctrlFreqLbl, &paramSmoothLbl, &useSmooth };
    for (auto* component : components) {
        addAndMakeVisible(component);
    }
    for (auto* combo : { &rltmOvsp, &rendOvsp, &ctrlFreqCmbo, &rltmAlgoCmbo, &rendAlgoCmbo }) {
        combo->addListener(this);
    }
    useSmooth.addListener(this);
    qualityTitle.setFont(FontOptions(18));
    modulationTitle.setFont(FontOptions(18));
    rltmTitle.setFont(FontOptions(15));
    rendTitle.setFont(FontOptions(15));
    rltmHqLabel.setMinimumHorizontalScale(0.9f);

    for (auto* label : { &qualityTitle, &modulationTitle }) {
        label->setColour(Label::textColourId, Colour::greyLevel(0.88f));
    }
    for (auto* label : { &rltmTitle, &rendTitle }) {
        label->setColour(Label::textColourId, Colour::greyLevel(0.68f));
        label->setJustificationType(Justification::centredLeft);
    }
    for (auto* label : { &rltmLabel, &rltmHqLabel, &paramSmoothLbl, &ctrlFreqLbl }) {
        label->setColour(Label::textColourId, Colour::greyLevel(0.76f));
        label->setJustificationType(Justification::centredRight);
    }
    useSmooth.setColour(ToggleButton::textColourId, Colour::greyLevel(0.76f));
    useSmooth.setColour(ToggleButton::tickColourId, Colours::orange);
    useSmooth.setColour(ToggleButton::tickDisabledColourId, Colour::greyLevel(0.58f));
    setSize(500, 350);
}

void QualityDialog::comboBoxChanged(ComboBox* box) {
    options.choose(box->getSelectedId(), [this] {
        repo->get<EditWatcher>("EditWatcher").setHaveEditedWithoutUndo(true);
    });
    updateSelections();
}

void QualityDialog::updateSelections() {
    // Retain C1's original notification modes, including absent BSpline rows.
    rltmOvsp.setSelectedId(options.selectedItem(Control::RealtimeFactor));
    rendOvsp.setSelectedId(options.selectedItem(Control::RenderFactor));
    ctrlFreqCmbo.setSelectedId(options.selectedItem(Control::ControlOrder), dontSendNotification);
    rltmAlgoCmbo.setSelectedId(options.selectedItem(Control::RealtimeResampling));
    rendAlgoCmbo.setSelectedId(options.selectedItem(Control::RenderResampling));
    useSmooth.setToggleState(options.facts().smoothing == 1, dontSendNotification);
}

void QualityDialog::buttonClicked(Button* button) {
    if (button == &useSmooth) {
        options.toggleSmoothing();
    }
    updateSelections();
}

void QualityDialog::resized() {
    const auto frame = Presentation::layout(getLocalBounds());
    qualityTitle.setBounds(frame.audioTitle);
    modulationTitle.setBounds(frame.modulationTitle);
    rltmTitle.setBounds(frame.realtimeTitle);
    rendTitle.setBounds(frame.renderTitle);
    rltmLabel.setBounds(frame.labels[0]);
    rltmHqLabel.setBounds(frame.labels[1]);
    ctrlFreqLbl.setBounds(frame.labels[2]);
    paramSmoothLbl.setBounds(frame.labels[3]);
    rltmOvsp.setBounds(frame.controls[0]);
    rendOvsp.setBounds(frame.controls[1]);
    ctrlFreqCmbo.setBounds(frame.controls[2]);
    rltmAlgoCmbo.setBounds(frame.controls[3]);
    rendAlgoCmbo.setBounds(frame.controls[4]);
    useSmooth.setBounds(frame.smoothing);
}

void QualityDialog::paint(Graphics& g) {
    g.fillAll(Colour::greyLevel(0.075f));
}

void QualityDialog::triggerOversample(int which) {
    rltmOvsp.setSelectedId(which, sendNotificationAsync);
}
