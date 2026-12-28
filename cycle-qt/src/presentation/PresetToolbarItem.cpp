#include "PresetToolbarItem.h"

namespace CycleQt {

PresetToolbarItem::PresetToolbarItem(QQuickItem* parent) :
        CalloutToolbarItem({ GeneralControlsPresentation::Cluster::Preset,
                GeneralControlsPresentation::presetButtons().front().cell,
                { GeneralControlsPresentation::presetButtons().begin(), GeneralControlsPresentation::presetButtons().end() },
                4, true }, parent) {
}

}
