#include "UI/Workspace.h"

namespace Daw {

using namespace juce;

namespace {

class AudioSettings final :
        public Component
    ,   private Timer {
public:
    AudioSettings(Session& owner, const Theme& theme) :
            session(owner)
        ,   palette(theme) {
        setName("Audio settings");
        setSize(400, 384);
        for (auto* choice : { &output, &rate, &buffer }) {
            addAndMakeVisible(choice);
            choice->setColour(ComboBox::backgroundColourId, palette.insetBackground);
            choice->setColour(ComboBox::textColourId, palette.text);
            choice->setColour(ComboBox::arrowColourId, palette.navigationAccent);
            choice->setColour(ComboBox::focusedOutlineColourId, palette.copper);
            choice->onChange = [this, choice] { apply(choice); };
        }
        output.setBounds(132, 48, 252, 28);
        rate.setBounds(132, 84, 252, 28);
        buffer.setBounds(132, 120, 252, 28);
        setupControls();
        error = session.startDevice();
        refresh();
        startTimerHz(4);
    }

    void paint(Graphics& g) override {
        g.fillAll(palette.surface);
        g.setFont(FontOptions(16.f, Font::bold));
        g.setColour(palette.text);
        g.drawText("Audio settings", 16, 10, 240, 28, Justification::centredLeft);
        g.setFont(FontOptions(14.f));
        g.drawText("Output", 16, 48, 110, 28, Justification::centredLeft);
        g.drawText("Sample rate", 16, 84, 110, 28, Justification::centredLeft);
        g.drawText("Buffer size", 16, 120, 110, 28, Justification::centredLeft);
        paintLatency(g);
        g.setColour(palette.text);
        g.setFont(FontOptions(14.f));
        g.drawText("Playhead delay", 16, 260, 150, 28, Justification::centredLeft);
        g.setColour(palette.mutedText);
        g.setFont(FontOptions(13.f));
        g.drawText("Positive values move the cursor later.", 16, 290, 368, 20, Justification::centredLeft);
        const int skipped = session.audio().skippedEffects();
        g.drawText(session.audio().lowLatency() ? String(skipped) + " skipped" : String(),
                277, 316, 107, 28, Justification::centredRight);
        g.setColour(error.isEmpty() ? palette.mutedText : palette.destructive);
        g.drawFittedText(error.isEmpty() ? "Skip delayed effects during playback. Exports keep all effects." : error,
                16, 344, 368, 32, Justification::centredLeft, 2);
    }

private:
    void setupControls() {
        addAndMakeVisible(done);
        done.setBounds(316, 10, 68, 28);
        done.setColour(TextButton::buttonColourId, palette.areaSelection);
        done.onClick = [this] {
            delay.hideTextBox(false);
            if (auto* box = findParentComponentOfClass<CallOutBox>()) {
                box->dismiss();
            }
        };
        addAndMakeVisible(delay);
        delay.setName("Playhead delay");
        delay.setDoubleClickReturnValue(true, 0.);
        delay.setBounds(220, 260, 164, 28);
        delay.setRange(-500., 500., 1.);
        delay.setTextValueSuffix(" ms");
        delay.setTextBoxStyle(Slider::TextBoxLeft, false, 88, 28);
        delay.setColour(Slider::textBoxTextColourId, palette.text);
        delay.setColour(Slider::textBoxBackgroundColourId, palette.insetBackground);
        delay.setColour(Slider::textBoxOutlineColourId, palette.border);
        delay.onValueChange = [this] { apply(nullptr); };
        addAndMakeVisible(monitor);
        monitor.setBounds(12, 316, 264, 28);
        monitor.setColour(ToggleButton::textColourId, palette.text);
        monitor.setColour(ToggleButton::tickColourId, palette.copper);
        monitor.setColour(ToggleButton::tickDisabledColourId, palette.strongBorder);
        monitor.onClick = [this] {
            session.audio().setLowLatency(monitor.getToggleState());
            repaint();
        };
    }

    void paintLatency(Graphics& g) const {
        auto* device = session.devices().getCurrentAudioDevice();
        const double ms = device ? 1000. / device->getCurrentSampleRate() : 0.;
        const int hardware = device ? device->getOutputLatencyInSamples() : 0;
        const int plugins = session.audio().latency();
        const auto duration = [ms](int frames) {
            return ms > 0. ? String(frames * ms, 1) + " ms" : String("—");
        };
        g.setColour(palette.insetBackground);
        g.fillRoundedRectangle(16.f, 162.f, 368.f, 84.f, 5.f);
        g.setColour(palette.text);
        g.setFont(FontOptions(14.f, Font::bold));
        g.drawText("Estimated latency", 28, 170, 184, 28, Justification::centredLeft);
        g.setFont(FontOptions(19.f, Font::bold));
        g.setColour(palette.copper);
        g.drawText(duration(hardware + plugins), 216, 170, 156, 28, Justification::centredRight);
        g.setFont(FontOptions(13.f));
        const auto metric = [&](int x, const String& label, const String& value) {
            g.setColour(palette.mutedText);
            g.drawText(label, x, 200, 110, 18, Justification::centredLeft);
            g.setColour(palette.text);
            g.drawText(value, x, 218, 110, 20, Justification::centredLeft);
        };
        metric(28, "Output", duration(hardware));
        metric(154, "Plugins", duration(plugins));
        metric(280, "Underruns", String(session.devices().getXRunCount()));
    }

    void apply(ComboBox* changed) {
        auto setup = session.devices().getAudioDeviceSetup();
        if (changed == &output) {
            setup.outputDeviceName = output.getText();
            setup.sampleRate = 0.;
            setup.bufferSize = 128;
        } else if (changed == &rate) {
            setup.sampleRate = rates[rate.getSelectedItemIndex()];
        } else if (changed == &buffer) {
            setup.bufferSize = buffer.getSelectedId();
        }
        error = session.configureOutput(setup, changed == &output ? 0 : roundToInt(delay.getValue()));
        refresh();
    }

    void refresh() {
        const auto& devices = session.devices();
        active = devices.getAudioDeviceSetup();
        auto* device = devices.getCurrentAudioDevice();
        auto* type = devices.getCurrentDeviceTypeObject();
        names = type ? type->getDeviceNames(false) : StringArray();
        output.clear(dontSendNotification);
        output.addItemList(names, 1);
        output.setSelectedItemIndex(names.indexOf(active.outputDeviceName), dontSendNotification);
        output.setTextWhenNothingSelected("Choose output");
        rate.clear(dontSendNotification);
        buffer.clear(dontSendNotification);
        for (Component* control : std::initializer_list<Component*> { &rate, &buffer, &delay }) {
            control->setEnabled(device != nullptr);
        }
        if (device) {
            rates = device->getAvailableSampleRates();
            for (double hz : rates) {
                rate.addItem(String(hz) + " Hz", rate.getNumItems() + 1);
            }
            rate.setSelectedItemIndex(rates.indexOf(active.sampleRate), dontSendNotification);
            for (int size : device->getAvailableBufferSizes()) {
                PopupMenu::Item item(String(size) + " samples");
                item.itemID = size;
                item.shortcutKeyDescription = String(size * 1000. / active.sampleRate, 2) + " ms";
                buffer.getRootMenu()->addItem(std::move(item));
            }
            buffer.setSelectedId(active.bufferSize, dontSendNotification);
        }
        delay.setValue(session.displayDelay(), dontSendNotification);
        monitor.setToggleState(session.audio().lowLatency(), dontSendNotification);
        repaint();
    }

    void timerCallback() override {
        const auto& devices = session.devices();
        auto* type = devices.getCurrentDeviceTypeObject();
        if (active != devices.getAudioDeviceSetup() || (type && type->getDeviceNames(false) != names)) {
            refresh();
        }
        repaint(16, 162, 368, 84);
        repaint(277, 316, 107, 28);
    }

    Session& session;
    Theme palette;
    ComboBox output { "Output" }, rate { "Sample rate" }, buffer { "Buffer size" };
    Slider delay { Slider::IncDecButtons, Slider::TextBoxLeft };
    ToggleButton monitor { "Low-latency monitoring" };
    TextButton done { "Done" };
    AudioDeviceManager::AudioDeviceSetup active;
    Array<double> rates;
    StringArray names;
    String error;
};

}

void Workspace::audioSettings() {
    auto panel = std::make_unique<AudioSettings>(session, palette);
    auto& box = CallOutBox::launchAsynchronously(std::move(panel), project.getBounds(), this);
    box.setDismissalMouseClicksAreAlwaysConsumed(true);
}

}
