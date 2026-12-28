#include "AutomationPanel.h"
#include "UI/CanvasChromePalette.h"

namespace CycleV2 {

AutomationPanel::AutomationPanel(AudioProcessor& owner, PluginParameters& parameters, Assign assign) {
    addAndMakeVisible(viewport);
    viewport.setViewedComponent(&content, false);
    viewport.setScrollBarsShown(true, false);
    for (auto* param : owner.getParameters()) {
        auto& target = dynamic_cast<Amaranth::HostParameter&>(*param);
        auto& row = *rows.emplace_back(std::make_unique<Row>());
        row.target = &target;
        row.name.setText(param->getName(64), dontSendNotification);
        row.name.setColour(Label::textColourId, CanvasChromePalette::text);
        auto& slider = row.slider;
        slider.setRange(0., 1.);
        slider.setTextBoxStyle(Slider::TextBoxRight, false, 100, 24);
        slider.setDoubleClickReturnValue(true, param->getDefaultValue());
        slider.setColour(Slider::trackColourId, CanvasChromePalette::focus);
        slider.setColour(Slider::thumbColourId, CanvasChromePalette::text);
        slider.setColour(Slider::textBoxOutlineColourId, CanvasChromePalette::border);
        slider.textFromValueFunction = [param](double v) {
            return param->getText((float) v, 16) + " " + param->getLabel();
        };
        slider.valueFromTextFunction = [param](const String& text) {
            return (double) param->getValueForText(text);
        };
        slider.updateText();
        bindings.bind(target, slider);
        content.addAndMakeVisible(row.name);
        content.addAndMakeVisible(slider);
        row.utility = parameters.utilityIndex(target);
        if (row.utility >= 0) {
            content.addAndMakeVisible(row.source);
            row.source.onChange = [assign, &row] {
                const auto id = row.source.getSelectedId() > 1 ? row.source.getText() : String();
                assign(nullptr, id, row.utility);
            };
        }
    }
    bindings.refresh();
    std::stable_partition(rows.begin(), rows.end(), [](const auto& row) { return row->utility < 0; });

    for (auto& slot : slots) {
        addAndMakeVisible(slot.name);
        addAndMakeVisible(slot.menu);
        slot.name.setText(slot.label, dontSendNotification);
        slot.name.setColour(Label::textColourId, CanvasChromePalette::mutedText);
        slot.menu.onChange = [assign, &slot] {
            assign(slot.field, slot.menu.getSelectedId() > 1 ? slot.menu.getText() : String(), -1);
        };
    }
}

void AutomationPanel::paint(Graphics& g) {
    g.fillAll(CanvasChromePalette::canvasBackground);
    g.setColour(CanvasChromePalette::surface);
    g.fillRect(0, 0, getWidth(), 66);
}

void AutomationPanel::resized() {
    auto area = getLocalBounds().reduced(14, 0);
    auto selectors = area.removeFromTop(66).reduced(0, 5);
    for (auto& slot : slots) {
        auto item = selectors.removeFromLeft(area.getWidth() / 3).reduced(4, 0);
        slot.name.setBounds(item.removeFromTop(23));
        slot.menu.setBounds(item.removeFromTop(27));
    }
    viewport.setBounds(area.reduced(0, 6));
    content.setSize(viewport.getWidth() - viewport.getScrollBarThickness(), 33 * (int) rows.size());
    auto lines = content.getLocalBounds();
    for (auto& row : rows) {
        auto line = lines.removeFromTop(33);
        row->name.setBounds(line.removeFromLeft(176));
        if (row->utility >= 0) {
            row->source.setBounds(line.removeFromLeft(138).reduced(3, 4));
        }
        row->slider.setBounds(line);
    }
}

void AutomationPanel::refresh(const PluginParameters& parameters, const PatchControls& controls,
        const Assignments& assignments, const Nodes& nodes) {
    for (auto& row : rows) {
        const bool assigned = parameters.isAssigned(*row->target, controls);
        row->slider.setEnabled(assigned);
        row->name.setAlpha(assigned ? 1.f : 0.5f);
        if (row->utility >= 0) {
            refreshMenu(row->source, NodeKind::ModulationSource, assignments.utilities[(size_t) row->utility],
                    assignments, nodes);
        }
    }
    for (auto& slot : slots) {
        refreshMenu(slot.menu, slot.kind, assignments.*slot.field, assignments, nodes);
    }
}

void AutomationPanel::refreshMenu(ComboBox& menu, NodeKind type, const String& assigned,
        const Assignments& assignments, const Nodes& nodes) {
    menu.clear(dontSendNotification);
    menu.addItem("Unassigned", 1);
    int chosen = 1;
    const auto& utilities = assignments.utilities;
    for (const auto& [kind, id] : nodes) {
        if (kind != type) {
            continue;
        }
        const int item = menu.getNumItems() + 1;
        menu.addItem(id, item);
        if (id == assigned) {
            chosen = item;
        } else if (kind == NodeKind::ModulationSource
                && std::find(utilities.begin(), utilities.end(), id) != utilities.end()) {
            menu.setItemEnabled(item, false);
        }
    }
    menu.setSelectedId(chosen, dontSendNotification);
}

}
