#include "TransportToolbarItem.h"

namespace CycleQt {

TransportToolbarItem::TransportToolbarItem(QQuickItem* parent) :
        CalloutToolbarItem({ GeneralControlsPresentation::Cluster::Transport,
                GeneralControlsPresentation::transportButtons().front().cell,
                { GeneralControlsPresentation::transportButtons().begin(), GeneralControlsPresentation::transportButtons().end() },
                3, false }, parent) {
}

QVariantMap TransportToolbarItem::pauseButton() const {
    const auto& button = GeneralControlsPresentation::pauseButton();
    return { { "cell", QPoint(button.cell.x, button.cell.y) }, { "help", QString::fromLatin1(button.help) },
             { "keys", QString::fromLatin1(button.keys) } };
}

}
