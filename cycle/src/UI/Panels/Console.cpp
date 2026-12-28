#include <App/Doc/Document.h>
#include <App/SingletonRepo.h>
#include <Definitions.h>
#include <UI/Presentation/ConsolePresentation.h>

#include "Console.h"
#include "../Layout/ResizerPullout.h"
#include "../../Binary/CycleImages.h"

Console::Console(SingletonRepo* repo) :
        IConsole(repo, "Console") {
    mouseparts = PNGImageFormat::loadFrom(CycleImages::mouseparts2_png, CycleImages::mouseparts2_pngSize);
}

void Console::init() {
  #if PLUGIN_MODE
    pullout = &getObj(ResizerPullout);

    addAndMakeVisible(pullout);
  #endif
}

void Console::timerCallback() {
    applyTransition(consoleState.tick([this] {
        return metadata();
    }));
}

void Console::paint(juce::Graphics& g) {
    ConsolePresentation::draw(g, mouseparts, consoleState.snapshot(), getWidth(), getHeight(), PLUGIN_MODE);
}

void Console::write(const juce::String& str, int priority) {
    applyTransition(consoleState.write(str, priority));
}

void Console::setMouseUsage(const MouseUsage& usage) {
    consoleState.setMouseUsage(usage);
}

void Console::setMouseUsage(bool left, bool right, bool scroll, bool middle) {
    consoleState.setMouseUsage(MouseUsage(left, right, scroll, middle));
}

void Console::setKeys(const juce::String& keys) {
    consoleState.setKeys(keys);
}

void Console::reset() {
    applyTransition(consoleState.reset([this] {
        return metadata();
    }));
}

ConsoleState::Metadata Console::metadata() {
    const auto& details = getObj(Document).getDetails();
    return { details.getName(), details.getAuthor() };
}

void Console::applyTransition(const ConsoleState::Transition& transition) {
    if (transition.timerMs > 0) {
        stopTimer();
        startTimer(transition.timerMs);
    }

    if (transition.repaint) {
        repaint();
    }

    if (transition.urgent) {
        if (auto* peer = getPeer()) {
            peer->performAnyPendingRepaintsNow();
        }
    }
}

void Console::resized() {
  #if PLUGIN_MODE
    Rectangle<int> bounds = getBounds().withPosition(0, -1);
    bounds.removeFromRight(2);
    pullout->setBounds(bounds.removeFromRight(24));
  #endif
}

void Console::addPullout() {
    addAndMakeVisible(pullout);
}
