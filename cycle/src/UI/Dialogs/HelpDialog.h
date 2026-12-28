#pragma once

#include "JuceHeader.h"

#include <App/AppConstants.h>
#include <App/SingletonAccessor.h>
#include <App/SingletonRepo.h>
#include <Definitions.h>
#include <UI/MiscGraphics.h>
#include <UI/Presentation/AboutPresentation.h>

#include "../../Binary/CycleImages.h"
#include "../CycleGraphicsUtils.h"
#include "../../Util/CycleEnums.h"

class HelpDialog :
        public juce::Component
    ,   public Button::Listener
    ,   public SingletonAccessor {
public:
    explicit HelpDialog(SingletonRepo* repo) :
            SingletonAccessor (repo, "HelpDialog")
        ,   closeButton       (AboutPresentation::closeLabel) {
        closeButton.addListener(this);
        addAndMakeVisible(&closeButton);

        logo = PNGImageFormat::loadFrom(CycleImages::cyclelogo_png, CycleImages::cyclelogo_pngSize);
    }

    void paint(Graphics& g) override {
        getObj(CycleGraphicsUtils).fillBlackground(this, g);

        const auto frame = AboutPresentation::frame(getWidth(), getHeight());
        g.setFont(FontOptions(AboutPresentation::textHeight));
        g.setColour(AboutPresentation::textInk());
        g.drawImageWithin(logo, frame.logo.getX(), frame.logo.getY(), frame.logo.getWidth(), frame.logo.getHeight(),
                RectanglePlacement::centred | RectanglePlacement::doNotResize, false);
        getObj(MiscGraphics).drawCentredText(g, frame.version,
                AboutPresentation::versionLine(getConstant(BuildNumber)), Justification::centred);
        getObj(MiscGraphics).drawCentredText(g, frame.attribution,
                AboutPresentation::attribution, Justification::centred);
    }

    void resized() override {
        closeButton.setBounds(AboutPresentation::frame(getWidth(), getHeight()).close);
    }

    void buttonClicked(Button* button) override {
        removeFromDesktop();
        setVisible(false);

        delete this;
    }

    Image logo;
    TextButton closeButton;
};
