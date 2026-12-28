#include <UI/Presentation/AuthoringToolPresentation.h>

#include "ToolToolbarItem.h"

namespace CycleQt {

ToolToolbarItem::ToolToolbarItem(QQuickItem* parent) :
        CalloutToolbarItem({ GeneralControlsPresentation::Cluster::Tool, GeneralControlsPresentation::toolTriggerCell(),
                { GeneralControlsPresentation::toolButtons().begin(), GeneralControlsPresentation::toolButtons().begin() + 3 },
                4, false }, parent) {
}

// Expose the translation through this item's Qt meta-object.
int ToolToolbarItem::toolForButton(int index) const { // NOLINT(readability-convert-member-functions-to-static)
    const auto& commands = AuthoringToolPresentation::commands();
    return index >= 0 && index < 3 ? commands[static_cast<std::size_t>(index)].tool : -1;
}

}
