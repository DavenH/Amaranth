#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "UI/Workspace.h"

namespace {
using namespace juce;
using namespace Daw;

TEST_CASE("Audio settings calibrate the live cursor without editing the project", "[daw][ui][.device]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), theme(".theme");
    Catalog catalog(cache.getFile());
    TemporaryFile preferences(".xml");
    Session session(catalog, preferences.getFile());
    const bool mesa = GENERATE(false, true);
    theme.getFile().replaceWithText(mesa ? "Mesa" : "Fold");
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setSize(980, 660);
    window.addToDesktop(ComponentPeer::windowIsTemporary);
    window.setTopLeftPosition(-2000, -2000);
    window.setVisible(true);
    REQUIRE(window.keyPressed(KeyPress(',', ModifierKeys::commandModifier, ',')));

    auto* box = dynamic_cast<CallOutBox*>(Component::getCurrentlyModalComponent());
    REQUIRE(box);
    auto* panel = box->getChildComponent(0);
    REQUIRE(panel);
    REQUIRE(panel->getName() == "Audio settings");
    REQUIRE(window.getLocalBounds().contains(box->getBounds()));
    Slider* delay = nullptr;
    ToggleButton* monitor = nullptr;
    TextButton* done = nullptr;
    int row = 0;
    for (auto* child : panel->getChildren()) {
        if (auto* choice = dynamic_cast<ComboBox*>(child)) {
            REQUIRE(choice->getRight() == panel->getWidth() - 16);
            REQUIRE(choice->getBounds().getCentreY() == 62 + row++ * 36);
        } else if (auto* slider = dynamic_cast<Slider*>(child)) {
            delay = slider;
        } else if (auto* toggle = dynamic_cast<ToggleButton*>(child)) {
            monitor = toggle;
        } else if (auto* button = dynamic_cast<TextButton*>(child)) {
            done = button;
        }
    }
    REQUIRE(row == 3);
    REQUIRE(delay);
    REQUIRE(done);
    REQUIRE(monitor);
    REQUIRE(delay->getRight() == done->getRight());
    REQUIRE(panel->getX() == box->getWidth() - panel->getRight());
    Component::SafePointer<Component> visible(panel);
    monitor->setToggleState(true, sendNotificationSync);
    REQUIRE(visible != nullptr);
    REQUIRE(session.audio().lowLatency());
    if (auto path = SystemStats::getEnvironmentVariable("DAW_OUTPUT_REVIEW", {}); path.isNotEmpty()) {
        for (int scale : { 1, 2 }) {
            FileOutputStream out(File(path).getChildFile(String(mesa ? "mesa" : "fold") + String(scale) + ".png"));
            REQUIRE(out.setPosition(0));
            REQUIRE(out.truncate().wasOk());
            const auto image = window.createComponentSnapshot(box->getBounds().expanded(8), true, (float) scale);
            REQUIRE(PNGImageFormat().writeImageToStream(image, out));
        }
    }
    if (session.devices().getCurrentAudioDevice()) {
        delay->showTextBox();
        auto* editor = dynamic_cast<TextEditor*>(Component::getCurrentlyFocusedComponent());
        REQUIRE(editor);
        editor->setText("-17");
        delay->hideTextBox(false);
        REQUIRE(session.displayDelay() == -17);
        for (int ms : { -500, 500, -37, 0 }) {
            delay->setValue(ms, sendNotificationSync);
            REQUIRE(session.displayDelay() == ms);
        }
    }
    done->triggerClick();
    for (int i = 0; visible && i < 20; ++i) {
        MessageManager::getInstance()->runDispatchLoopUntil(25);
    }
    REQUIRE(visible == nullptr);
    REQUIRE_FALSE(Component::getCurrentlyModalComponent());
    REQUIRE_FALSE(session.dirty());
}

TEST_CASE("Output preferences survive restart and audible time tracks the device", "[daw][.device]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), preferences(".xml");
    Catalog catalog(cache.getFile());
    AudioDeviceManager::AudioDeviceSetup setup;
    {
        Session session(catalog, preferences.getFile());
        REQUIRE(session.startDevice().isEmpty());
        auto* device = session.devices().getCurrentAudioDevice();
        REQUIRE(device);
        setup = session.devices().getAudioDeviceSetup();
        if (device->getAvailableBufferSizes().contains(128)) {
            CHECK(setup.bufferSize == 128);
        }
        const double seconds = device->getOutputLatencyInSamples() / setup.sampleRate;
        session.audio().seek(0., true);
        MessageManager::getInstance()->runDispatchLoopUntil(roundToInt(seconds * 1000) + 180);
        const double lead = (session.audio().position.load() - session.audibleBeat()) * 0.5;
        CAPTURE(lead, seconds);
        REQUIRE(session.audibleBeat() > 0.);
        REQUIRE(std::abs(lead - seconds) < 0.02 + setup.bufferSize / setup.sampleRate);
        REQUIRE(session.configureOutput(setup, 37).isEmpty());
        auto invalid = setup;
        invalid.outputDeviceName = "Missing-" + Uuid().toString();
        REQUIRE(session.configureOutput(invalid, 99).isNotEmpty());
        REQUIRE(session.devices().getAudioDeviceSetup() == setup);
        REQUIRE(session.displayDelay() == 37);
    }
    Session restored(catalog, preferences.getFile());
    REQUIRE(restored.startDevice().isEmpty());
    REQUIRE(restored.devices().getAudioDeviceSetup() == setup);
    REQUIRE(restored.displayDelay() == 37);
}

}
