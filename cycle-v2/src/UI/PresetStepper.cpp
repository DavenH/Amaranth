#include "UI/PresetStepper.h"

#include <algorithm>
#include <UI/HeadingFont.h>

#include "UI/CanvasChromePalette.h"
#include "UI/WorkspaceDock.h"

namespace CycleV2 {

using namespace juce;

PresetStepper::Control::Control(const String& id, const String& label, int direction) :
        Button(label)
    ,   step(direction) {
    setComponentID(id);
    setTitle(label);
    setTooltip(label);
    setMouseClickGrabsKeyboardFocus(false);
    setMouseCursor(MouseCursor::PointingHandCursor);
}

void PresetStepper::Control::paintButton(Graphics& graphics, bool hovered, bool down) {
    auto bounds = getLocalBounds().toFloat();
    const bool active = hovered || down || hasKeyboardFocus(false);
    if (active) {
        graphics.setColour(CanvasChromePalette::raisedSurface);
        graphics.fillRoundedRectangle(bounds, 4.f);
    }
    graphics.setColour(active ? CanvasChromePalette::text : CanvasChromePalette::mutedText);
    if (step != 0) {
        WorkspaceDock::paintIcon(graphics, bounds,
                step < 0 ? WorkspaceDockIcon::ChevronLeft : WorkspaceDockIcon::ChevronRight);
        return;
    }
    graphics.setFont(Amaranth::headingFont(10.f));
    graphics.drawText("PRESET", bounds.removeFromTop(15.f), Justification::centred);
    graphics.setColour(CanvasChromePalette::text);
    graphics.setFont(Amaranth::headingFont(15.f));
    graphics.drawText(getButtonText(), bounds, Justification::centredTop, true);
}

PresetStepper::PresetStepper() {
    for (auto* control : { &previous, &name, &next }) {
        addAndMakeVisible(*control);
        control->onClick = [this, control] {
            if (control->step != 0) {
                advance(control->step);
            } else if (onBrowse) {
                onBrowse();
            }
        };
    }
    name.setButtonText("Untitled");
}

void PresetStepper::configure(std::vector<File> roots,
        std::function<void(const File&)> open, String fallback) {
    onOpen = std::move(open);
    hostName = std::move(fallback);
    if (current == File() && currentTitle.isEmpty() && hostName.isNotEmpty()) {
        name.setButtonText(hostName + (modified ? " *" : ""));
        name.setTooltip("Browse presets (" + hostName + ")");
    }
    previous.setEnabled(false);
    next.setEnabled(false);
    index = std::make_unique<PresetLibraryIndex>(std::move(roots), [this](const auto& records, const auto&) {
        files.clear();
        for (const auto& record : records) {
            files.push_back(record.file);
        }
        previous.setEnabled(!files.empty());
        next.setEnabled(!files.empty());
    });
    index->start(PresetLibraryIndex::Scan::FileNames);
}

void PresetStepper::setCurrent(const File& file, const String& title, bool dirty) {
    if (current == file && currentTitle == title && modified == dirty) {
        return;
    }
    current = file;
    currentTitle = title;
    modified = dirty;
    auto text = title.isNotEmpty() ? title : file != File() ? file.getFileNameWithoutExtension() : hostName;
    if (text.isEmpty()) {
        text = "Untitled";
    }
    name.setButtonText(text + (dirty ? " *" : ""));
    name.setTooltip("Browse presets (" + text + ")");
}

void PresetStepper::advance(int direction) {
    if (!onOpen || files.empty()) {
        return;
    }
    const auto found = std::find_if(files.begin(), files.end(), [this](const File& file) {
        return current != File() ? file == current : file.getFileNameWithoutExtension() == hostName;
    });
    const int count = (int) files.size();
    const int position = found == files.end()
            ? (direction > 0 ? -1 : 0) : (int) (found - files.begin());
    for (int offset = 1; offset <= count; ++offset) {
        const auto& file = files[(size_t) ((position + count + direction * offset) % count)];
        if (file != current && file.existsAsFile()) {
            onOpen(file);
            return;
        }
    }
}

void PresetStepper::resized() {
    auto bounds = getLocalBounds().reduced(7, 10);
    previous.setBounds(bounds.removeFromLeft(24));
    next.setBounds(bounds.removeFromRight(24));
    name.setBounds(bounds);
}

void PresetStepper::paint(Graphics& graphics) {
    graphics.fillAll(CanvasChromePalette::dockSurface);
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawHorizontalLine(getHeight() - 1, 0.f, (float) getWidth());
    graphics.drawRoundedRectangle(getLocalBounds().toFloat().reduced(5.5f, 8.5f), 5.f, 1.f);
}

}
