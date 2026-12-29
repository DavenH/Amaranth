#pragma once

#include "PatchControls.h"
#include "UI/Editors/PropertyControls.h"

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
    struct Row final : Component {
        Row(Amaranth::HostParameter& parameter, const String& caption, int utilityIndex);
        void resized() override;

        Amaranth::HostParameter& target;
        PropertySliderRow control;
        int utility;
        ComboBox source;
    };

    struct Slot {
        String label;
        NodeKind kind;
        String Assignments::* field;
        Label name;
        ComboBox menu {};
        std::vector<Row*> controls;
    };

    static void refreshMenu(ComboBox& menu, NodeKind type, const String& assigned,
            const Assignments& assignments, const Nodes& nodes);

    void layoutRows(int width);

    Component content;
    Viewport viewport;
    Label utilityHeading;
    Label emptyMessage;
    std::vector<Row*> globalControls;
    std::vector<Row*> utilities;
    Slot slots[3] {
        { "Unison", NodeKind::Unison, &Assignments::unison },
        { "Delay", NodeKind::Delay, &Assignments::delay },
        { "Reverb", NodeKind::Reverb, &Assignments::reverb }
    };
    std::vector<std::unique_ptr<Row>> rows;
    Amaranth::HostParameters bindings;
};

}
