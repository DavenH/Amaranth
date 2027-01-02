#pragma once

#include <Midi/CanvasChromePalette.h>
#include <UI/Properties/CanvasChromeMetrics.h>
#include <UI/Properties/PropertyControls.h>
#include <UI/Properties/PropertySegmentedSelector.h>

#include "Processor.h"

namespace Effects {

class DistortionControls final : public Component {
    using Selector = Amaranth::Properties::PropertySegmentedSelector;

    class Command final : public TextButton {
    public:
        Command(String id, String text) : TextButton(text) {
            setComponentID(id);
            setWantsKeyboardFocus(true);
            setMouseCursor(MouseCursor::PointingHandCursor);
        }

        void paintButton(Graphics& g, bool over, bool down) override {
            if (isEnabled() && (over || down || hasKeyboardFocus(false))) {
                g.setColour(Colours::white.withAlpha(down ? 0.16f : 0.08f));
                g.fillRoundedRectangle(getLocalBounds().toFloat(), Amaranth::Properties::CanvasChromeMetrics::controlCornerRadius);
            }
            g.setColour(Amaranth::CanvasChromePalette::text.withMultipliedAlpha(isEnabled() ? 1.f : 0.38f));
            g.setFont(FontOptions(Amaranth::Properties::CanvasChromeMetrics::labelFontSize));
            g.drawText(getButtonText(), getLocalBounds(), Justification::centred);
        }
    };

public:
    explicit DistortionControls(Component& editor) {
        editor.addAndMakeVisible(orderTitle);
        editor.addAndMakeVisible(order);
        editor.addAndMakeVisible(autoTitle);
        editor.addAndMakeVisible(level);
        orderTitle.setBounds(122, 10, 52, 24);
        order.setBounds(180, 10, 184, 24);
        autoTitle.setBounds(385, 10, 80, 24);
        level.setBounds(471, 10, 76, 24);
        Amaranth::Properties::stylePropertyLabel(orderTitle, "Order");
        Amaranth::Properties::stylePropertyLabel(autoTitle, "Auto gain");

        addAndMakeVisible(shape);
        addAndMakeVisible(body);
        addAndMakeVisible(view);
        addAndMakeVisible(open);
        addAndMakeVisible(fit);
        addAndMakeVisible(reset);
    }

    void attach(Processor& effect, std::function<void()> refresh) {
        const auto bind = [&](Selector& selector, String id) {
            auto* attachment = attachments.add(new ParameterAttachment(*effect.state.getParameter(id),
                    [&selector, refresh](float v) {
                        selector.setSelectedValue(v > 0 ? "1" : "0");
                        refresh();
                    }));
            selector.onChange = [attachment](const String& v) {
                attachment->setValueAsCompleteGesture(v.getFloatValue());
            };
            attachment->sendInitialUpdate();
        };
        bind(shape, "shape");
        bind(body, "ir");
        bind(order, "first");
        bind(level, "auto");
    }

    void resized() override {
        const int split = getWidth() / 2;
        shape.setBounds(108, 6, 76, 24);
        body.setBounds(split + 108, 6, 76, 24);
        view.setBounds(split + 196, 6, 112, 24);
        open.setBounds(split + 320, 4, 48, 28);
        fit.setBounds(split + 368, 4, 60, 28);
        reset.setBounds(split + 428, 4, getWidth() - split - 428, 28);
    }

    void paint(Graphics& g) override {
        namespace Chrome = Amaranth::CanvasChromePalette;
        g.fillAll(Chrome::surface);
        g.setColour(Chrome::text);
        g.setFont(FontOptions(Amaranth::Properties::CanvasChromeMetrics::sectionTitleFontSize, Font::bold));
        g.drawText("Waveshaper", 8, 0, 98, getHeight(), Justification::centredLeft);
        g.drawText("IR modeller", getWidth() / 2 + 8, 0, 98, getHeight(), Justification::centredLeft);
    }

    bool shaperOn() const { return shape.selectedValue() == "1"; }
    bool impulseOn() const { return body.selectedValue() == "1"; }

    Selector view {{
        { "Waveform", "wave", "editWave", "View the sample or edit the impulse curve" },
        { "Gain", "gain", "editGain", "Edit the impulse gain envelope" }
    }};
    Command open { "loadIR", "Load..." };
    Command fit { "fitIR", "Fit curve" };
    Command reset { "resetIR", "Reset IR" };

private:
    Label orderTitle;
    Label autoTitle;
    Selector order {{
        { "Shaper first", "0", "shapeFirst", "Apply the waveshaper before the impulse" },
        { "IR first", "1", "first", "Filter the input before waveshaping" }
    }};
    Selector level {{
        { "Off", "0", "autoOff", "Disable level compensation" },
        { "On", "1", "auto", "Compensate for waveshaper gain at a -12 dB reference level" }
    }};
    Selector shape {{
        { "Off", "0", "shapeOff", "Bypass the waveshaper" },
        { "On", "1", "shape", "Enable the waveshaper" }
    }};
    Selector body {{
        { "Off", "0", "irOff", "Bypass the impulse and its gain envelope" },
        { "On", "1", "ir", "Enable the impulse and its gain envelope" }
    }};
    OwnedArray<ParameterAttachment> attachments;
};

}
