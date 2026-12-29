#include "AutomationPanel.h"
#include "UI/CanvasChromePalette.h"

namespace CycleV2 {

namespace {

void styleHeading(Component& parent, Label& label, const String& title) {
    label.setText(title, dontSendNotification);
    label.setBorderSize({});
    label.setFont(FontOptions(15.f).withStyle("Bold"));
    label.setColour(Label::textColourId, CanvasChromePalette::text);
    parent.addAndMakeVisible(label);
}

void styleTarget(Component& parent, ComboBox& menu, const String& title) {
    menu.setTitle(title + " target");
    menu.setColour(ComboBox::backgroundColourId, CanvasChromePalette::raisedSurface);
    menu.setColour(ComboBox::outlineColourId, CanvasChromePalette::border);
    menu.setColour(ComboBox::textColourId, CanvasChromePalette::text);
    menu.setColour(ComboBox::arrowColourId, CanvasChromePalette::mutedText);
    parent.addAndMakeVisible(menu);
}

}

AutomationPanel::Row::Row(Amaranth::HostParameter& parameter, const String& caption, int utilityIndex) :
        target(parameter)
    ,   control(*this, caption)
    ,   utility(utilityIndex) {
    auto& slider = control.slider;
    slider.setTitle(parameter.getName(64));
    slider.setComponentID(parameter.getParameterID());
    slider.setRange(0., 1.);
    slider.setScrollWheelEnabled(false);
    slider.setColour(Slider::trackColourId, CanvasChromePalette::focus);
    control.label.setFont(FontOptions(13.f));
    control.label.setBorderSize({});
    control.value.setFont(FontOptions(13.f));
    AudioProcessorParameter& host = parameter;
    control.configureValuePresentation(
            [&host](double value) {
                return host.getText((float) value, 16) + " " + host.getLabel();
            },
            [&host](const String& text) -> std::optional<double> {
                if (!parsePropertyNumber(text, host.getLabel())) {
                    return {};
                }
                return host.getValueForText(text);
            },
            host.getDefaultValue(), 0.01, 0.0001, "Shift for fine adjustment");
}

void AutomationPanel::Row::resized() {
    auto line = getLocalBounds();
    if (utility < 0) {
        control.setBounds(line, 122, 8, 80);
    } else {
        const auto number = line.removeFromLeft(26);
        source.setBounds(line.removeFromLeft(128).reduced(0, 3));
        control.setBounds(line, 0, 8, 62);
        control.label.setBounds(number);
    }
    control.label.setJustificationType(Justification::centredLeft);
}

AutomationPanel::AutomationPanel(AudioProcessor& owner, PluginParameters& parameters, Assign assign) {
    addAndMakeVisible(viewport);
    viewport.setViewedComponent(&content, false);
    viewport.setScrollBarsShown(true, false);
    viewport.setScrollBarThickness(8);
    viewport.getVerticalScrollBar().setColour(ScrollBar::thumbColourId, CanvasChromePalette::strongBorder);

    for (auto& slot : slots) {
        styleHeading(content, slot.name, slot.label);
        styleTarget(content, slot.menu, slot.label);
        slot.menu.onChange = [assign, &slot] {
            assign(slot.field, slot.menu.getSelectedId() > 1 ? slot.menu.getText() : String(), -1);
        };
    }
    styleHeading(content, utilityHeading, "Modulation utilities");
    stylePropertyLabel(emptyMessage, "Set a Modulation Source to Constant to assign a utility.");
    emptyMessage.setJustificationType(Justification::centredLeft);
    emptyMessage.setBorderSize({});
    content.addAndMakeVisible(emptyMessage);

    for (auto* param : owner.getParameters()) {
        auto& target = dynamic_cast<Amaranth::HostParameter&>(*param);
        const int utility = parameters.utilityIndex(target);
        auto caption = param->getName(64).replace("Morph Blue", "Blue");
        auto* group = &globalControls;
        for (auto& slot : slots) {
            if (target.getParameterID().startsWithIgnoreCase(slot.label + ".")) {
                group = &slot.controls;
                caption = caption.fromFirstOccurrenceOf(" ", false, false);
                break;
            }
        }
        if (utility >= 0) {
            caption = String(utility + 1).paddedLeft('0', 2);
            group = &utilities;
        }
        auto& row = *rows.emplace_back(std::make_unique<Row>(target, caption, utility));
        content.addAndMakeVisible(row);
        group->push_back(&row);
        bindings.bind(target, row.control.slider, {}, [&row](float) { row.control.refreshValueText(); });
        if (utility >= 0) {
            styleTarget(row, row.source, param->getName(64));
            row.source.onChange = [assign, &row] {
                const auto id = row.source.getSelectedId() > 1 ? row.source.getText() : String();
                assign(nullptr, id, row.utility);
            };
        }
    }
    bindings.refresh();
}

void AutomationPanel::paint(Graphics& g) {
    g.fillAll(CanvasChromePalette::surface);
    g.setColour(CanvasChromePalette::border);
    g.drawVerticalLine(0, 0.f, (float) getHeight());
}

void AutomationPanel::resized() {
    if (getWidth() == 0) {
        return;
    }
    viewport.setBounds(getLocalBounds());
    layoutRows(getWidth());
    if (content.getHeight() > getHeight()) {
        layoutRows(getWidth() - viewport.getScrollBarThickness());
    }
}

void AutomationPanel::layoutRows(int width) {
    constexpr int inset = 16;
    constexpr int gap = 12;
    const int heightForRows = getHeight() - 2 * inset - ((int) std::size(slots) + 1) * gap;
    // Each target has a header, followed by the utility heading and empty state.
    const int baseRows = (int) (rows.size() - utilities.size() + std::size(slots)) + 2;
    const int stride = jlimit(PropertyControlMetrics::rowHeight, 32, heightForRows / baseRows);
    int y = inset;
    const auto nextRow = [&] {
        const Rectangle<int> line(inset, y, width - 2 * inset, stride);
        y += stride;
        return line;
    };
    for (auto* row : globalControls) {
        row->setBounds(nextRow());
    }
    for (auto& slot : slots) {
        y += gap;
        auto header = nextRow();
        slot.menu.setBounds(header.removeFromRight(172).reduced(0, 3));
        slot.name.setBounds(header);
        for (auto* row : slot.controls) {
            row->setBounds(nextRow());
        }
    }
    y += gap;
    utilityHeading.setBounds(nextRow());
    if (emptyMessage.isVisible()) {
        emptyMessage.setBounds(nextRow());
    } else {
        for (auto* row : utilities) {
            row->setBounds(nextRow());
        }
    }
    content.setSize(width, y + inset);
}

void AutomationPanel::refresh(const PluginParameters& parameters, const PatchControls& controls,
        const Assignments& assignments, const Nodes& nodes) {
    const bool hasSources = std::any_of(nodes.begin(), nodes.end(), [](const auto& node) {
        return node.first == NodeKind::ModulationSource;
    });
    emptyMessage.setVisible(!hasSources);
    for (auto& row : rows) {
        auto& control = row->control;
        const bool assigned = parameters.isAssigned(row->target, controls);
        const bool visible = row->utility < 0 || hasSources;
        control.slider.setEnabled(assigned);
        control.value.setEnabled(assigned);
        control.label.setColour(Label::textColourId, assigned ? CanvasChromePalette::text
                : CanvasChromePalette::mutedText);
        row->setVisible(visible);
        if (row->utility >= 0 && visible) {
            refreshMenu(row->source, NodeKind::ModulationSource, assignments.utilities[(size_t) row->utility],
                    assignments, nodes);
        }
    }
    for (auto& slot : slots) {
        refreshMenu(slot.menu, slot.kind, assignments.*slot.field, assignments, nodes);
        slot.menu.setEnabled(slot.menu.getNumItems() > 1);
    }
    resized();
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
