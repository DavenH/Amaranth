#pragma once

#include "PatchControls.h"

namespace CycleV2 {

class AutomationPanel final : public Component {
public:
    using Assign = std::function<void(String Assignments::*, const String&, int)>;
    using Nodes = std::vector<std::pair<NodeKind, String>>;

    AutomationPanel(AudioProcessor& owner, PluginParameters& parameters, Assign assign);
    void refresh(const PluginParameters& parameters, const PatchControls& controls,
            const Assignments& assignments, const Nodes& nodes);
    void paint(Graphics& g) override;
    void resized() override;

private:
    struct Row {
        Amaranth::HostParameter* target {};
        Label name;
        Slider slider;
        int utility { -1 };
        ComboBox source;
    };

    struct Slot {
        String label;
        NodeKind kind;
        String Assignments::* field;
        Label name;
        ComboBox menu {};
    };

    static void refreshMenu(ComboBox& menu, NodeKind type, const String& assigned,
            const Assignments& assignments, const Nodes& nodes);

    Component content;
    Viewport viewport;
    Slot slots[3] {
        { "Unison", NodeKind::Unison, &Assignments::unison },
        { "Delay", NodeKind::Delay, &Assignments::delay },
        { "Reverb", NodeKind::Reverb, &Assignments::reverb }
    };
    std::vector<std::unique_ptr<Row>> rows;
    Amaranth::HostParameters bindings;
};

}
