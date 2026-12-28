#include "UI/ParameterEditor.h"

#include "UI/DialogLookAndFeel.h"
#include "UI/ParameterControl.h"

namespace Daw {

using namespace juce;

namespace {
constexpr int margin = 10;
constexpr int cellWidth = 148;
constexpr int cellHeight = 124;
constexpr int rowGap = 10;
constexpr int maxHeight = 546;

// JUCE's VST3 wrapper appends 128 CCs, channel pressure and pitch bend per
// channel. Match the entire bank so similarly named plugin controls survive.
Range<int> juceMidiMappings(AudioPluginInstance& plugin) {
    constexpr int perChannel = 130;
    constexpr int bankSize = 16 * perChannel;
    const auto& parameters = plugin.getParameters();
    const int first = parameters.size() - bankSize;
    if (first < 0 || plugin.getPluginDescription().pluginFormatName != "VST3") {
        return {};
    }
    for (int i = 0; i < bankSize; ++i) {
        auto* parameter = parameters[first + i];
        const auto name = "MIDI CC " + String(i / perChannel) + "|" + String(i % perChannel);
        if (parameter->isAutomatable() || parameter->getName(64) != name) {
            return {};
        }
    }
    return { first, parameters.size() };
}
}

ParameterEditor::ParameterEditor(AudioPluginInstance& owner, const Theme& theme, std::function<void()> edited) :
        AudioProcessorEditor(owner)
    ,   midiMappings(juceMidiMappings(owner))
    ,   onEdit(std::move(edited)) {
    setOpaque(true);
    addAndMakeVisible(viewport);
    viewport.setViewedComponent(&grid, false);
    viewport.setScrollBarsShown(true, false);
    addGroup(owner.getParameterTree(), {});
    setTheme(theme);

    int count = 0;
    for (auto& section : sections) {
        count = jmax(count, section.count);
    }
    const int columns = count <= 5 ? count : (count <= 8 ? (count + 1) / 2 : 5);
    int width = jmax(240, columns * cellWidth + 2 * margin);
    const int height = count ? layout(width) : 84;
    if (height > maxHeight) {
        width += viewport.getScrollBarThickness();
    }
    setResizable(true, false);
    setSize(width, jmin(height, maxHeight));
    startTimerHz(24);
}

ParameterEditor::~ParameterEditor() {
    stopTimer();
    viewport.setViewedComponent(nullptr, false);
    setLookAndFeel(nullptr);
}

void ParameterEditor::addGroup(const AudioProcessorParameterGroup& group, const String& path) {
    bool newSection = true;
    for (auto* node : group) {
        if (auto* child = node->getGroup()) {
            const auto title = child->getName().trim();
            addGroup(*child, path.isEmpty() || title.isEmpty() ? path + title : path + "  ›  " + title);
            newSection = true;
        } else if (auto* parameter = node->getParameter()) {
            if (midiMappings.contains(parameter->getParameterIndex())) {
                continue;
            }
            if (newSection) {
                auto heading = std::make_unique<Label>("", path);
                heading->setFont(FontOptions(14.f).withStyle("Bold"));
                grid.addAndMakeVisible(*heading);
                sections.push_back({ std::move(heading), (int) cells.size(), 0 });
                newSection = false;
            }
            cells.push_back({ parameter, {}, nullptr });
            ++sections.back().count;
        }
    }
}

void ParameterEditor::setTheme(const Theme& theme) {
    palette = theme;
    auto next = std::make_unique<Amaranth::DialogLookAndFeel>(Amaranth::DialogColours {
            theme.surface, theme.insetBackground, theme.text, theme.border,
            theme.copper, theme.areaSelection, theme.raisedSurface });
    next->setColour(Slider::rotarySliderOutlineColourId, theme.border);
    next->setColour(Slider::rotarySliderFillColourId, theme.copper);
    next->setColour(Slider::thumbColourId, theme.text);
    next->setColour(Label::textColourId, theme.text);
    next->setColour(ScrollBar::thumbColourId, theme.mutedText);
    setLookAndFeel(next.get());
    style = std::move(next);
    for (auto& section : sections) {
        section.heading->setColour(Label::textColourId, theme.copper);
    }
    for (auto& cell : cells) {
        if (cell.control) {
            cell.control->setTheme(theme);
        }
    }
    repaint();
}

void ParameterEditor::paint(Graphics& g) {
    g.fillAll(palette.surface);
    if (cells.empty()) {
        g.setColour(palette.mutedText);
        g.drawText("No exposed parameters", getLocalBounds(), Justification::centred);
    }
}

int ParameterEditor::layout(int width) {
    const int available = jmax(1, width - 2 * margin);
    const int columns = jmax(1, available / cellWidth);
    int top = margin;
    for (auto& section : sections) {
        if (section.heading->getText().isNotEmpty()) {
            section.heading->setBounds(margin, top, available, 24);
            top += 24;
        }
        const int across = jmin(columns, section.count);
        for (int i = 0; i < section.count; ++i) {
            const int column = i % across;
            const int remaining = section.count - (i - column);
            const int inset = jmax(0, across - remaining) * available / (2 * across);
            const int x = available * column / across;
            const int right = available * (column + 1) / across;
            auto& cell = cells[section.first + i];
            cell.bounds = { margin + inset + x, top + (i / across) * (cellHeight + rowGap), right - x, cellHeight };
            if (cell.control) {
                cell.control->setBounds(cell.bounds);
            }
        }
        top += ((section.count + across - 1) / across) * (cellHeight + rowGap) - rowGap;
    }
    return top + margin;
}

void ParameterEditor::resized() {
    viewport.setBounds(getLocalBounds());
    int width = getWidth();
    int height = layout(width);
    if (height > getHeight()) {
        width = jmax(1, width - viewport.getScrollBarThickness());
        height = layout(width);
    }
    grid.setSize(width, height);
    refreshVisible();
}

void ParameterEditor::View::visibleAreaChanged(const Rectangle<int>&) {
    owner.refreshVisible();
}

void ParameterEditor::timerCallback() {
    if (isShowing()) {
        refreshVisible();
    }
}

void ParameterEditor::refreshVisible() {
    const auto area = viewport.getViewArea();
    if (area.isEmpty()) {
        return;
    }
    auto first = std::lower_bound(cells.begin(), cells.end(), area.getY(),
            [](const auto& cell, int y) { return cell.bounds.getBottom() <= y; });
    for (; first != cells.end() && first->bounds.getY() < area.getBottom(); ++first) {
        if (!first->control) {
            first->control = std::make_unique<ParameterControl>(*first->parameter, onEdit);
            grid.addAndMakeVisible(*first->control);
            first->control->setTheme(palette);
            first->control->setBounds(first->bounds);
        } else {
            first->control->refresh();
        }
    }
}

}
