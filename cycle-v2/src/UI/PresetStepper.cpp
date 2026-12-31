#include "UI/PresetStepper.h"

#include <algorithm>
#include <map>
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
    graphics.setColour(active ? CanvasChromePalette::strongBorder : CanvasChromePalette::border);
    graphics.drawRoundedRectangle(bounds.reduced(0.5f), 5.f, 1.f);
    const auto arrow = bounds.removeFromRight(24.f).getCentre();
    Path chevron;
    chevron.addTriangle(arrow.x - 3.5f, arrow.y - 2.f, arrow.x + 3.5f, arrow.y - 2.f, arrow.x, arrow.y + 2.f);
    graphics.setColour(CanvasChromePalette::mutedText);
    graphics.fillPath(chevron);
    graphics.setColour(CanvasChromePalette::text);
    graphics.setFont(Amaranth::headingFont(18.5f));
    graphics.drawText(getButtonText(), bounds.withTrimmedLeft(9.f), Justification::centredLeft, true);
}

PresetStepper::PresetStepper() {
    for (auto* control : { &previous, &name, &next }) {
        addAndMakeVisible(*control);
        control->onClick = [this, control] {
            if (control->step != 0) {
                advance(control->step);
            } else {
                showMenu();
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
        presets = records;
        previous.setEnabled(!presets.empty());
        next.setEnabled(!presets.empty());
    });
    index->start();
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
    if (!onOpen || presets.empty()) {
        return;
    }
    const auto found = std::find_if(presets.begin(), presets.end(), [this](const auto& preset) {
        const auto& file = preset.file;
        return current != File() ? file == current : file.getFileNameWithoutExtension() == hostName;
    });
    const int count = (int) presets.size();
    const int position = found == presets.end()
            ? (direction > 0 ? -1 : 0) : (int) (found - presets.begin());
    for (int offset = 1; offset <= count; ++offset) {
        const auto& file = presets[(size_t) ((position + count + direction * offset) % count)].file;
        if (file != current && file.existsAsFile()) {
            onOpen(file);
            return;
        }
    }
}

void PresetStepper::showMenu() {
    PopupMenu menu;
    menu.setLookAndFeel(&WorkspaceDock::menuLookAndFeel());
    const SafePointer<PresetStepper> safe(this);
    menu.addItem("Browse...", [safe] {
        if (safe != nullptr && safe->onBrowse) {
            safe->onBrowse();
        }
    });
    menu.addSeparator();
    std::map<String, PopupMenu> groups;
    for (const auto& preset : presets) {
        if (!preset.metadataReady) {
            menu.addItem(1, "Reading preset tags...", false);
            break;
        }
        const auto& tags = preset.presentation.tags;
        const auto tag = tags.isEmpty() ? String() : tags[0].trim();
        groups[tag.isEmpty() ? String("Untagged") : tag].addItem(preset.name, true,
                preset.file == current, [safe, file = preset.file] {
                    if (safe != nullptr && safe->onOpen) {
                        safe->onOpen(file);
                    }
                });
    }
    for (auto& [tag, group] : groups) {
        menu.addSubMenu(tag, group);
    }
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&name)
            .withTargetScreenArea(name.getScreenBounds()).withDeletionCheck(*this));
}

void PresetStepper::resized() {
    auto bounds = getLocalBounds().reduced(0, 11);
    const int step = getWidth() < 200 ? 22 : 24;
    bounds.removeFromLeft(12);
    bounds.removeFromRight(getWidth() < 200 ? 6 : 12);
    next.setBounds(bounds.removeFromRight(step));
    previous.setBounds(bounds.removeFromRight(step));
    bounds.removeFromRight(5);
    name.setBounds(bounds);
}

void PresetStepper::paint(Graphics& graphics) {
    graphics.setColour(CanvasChromePalette::border);
    graphics.drawVerticalLine(getWidth() - 1, 17.f, getHeight() - 17.f);
}

}
