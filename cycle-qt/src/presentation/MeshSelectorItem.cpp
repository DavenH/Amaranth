#include <QPainter>

#include <UI/Presentation/IconButtonPresentation.h>

#include "MeshSelectorItem.h"

namespace CycleQt {

MeshSelectorItem::MeshSelectorItem(QQuickItem* parent) : IconButtonItem(parent) {
    setIconCell({ 4, 0 });
    const QImage atlas(QStringLiteral(":/cycle-native/resources/cycle-v1/icons.png"));
    for (std::size_t orientation = 0; orientation < m_pullouts.size(); ++orientation) {
        const auto cell = IconButtonPresentation::atlasCell(7, 6 + int(orientation));
        auto& pullout = m_pullouts[orientation];
        pullout = atlas.copy(cell.getX(), cell.getY(), cell.getWidth(), cell.getHeight());
        Q_ASSERT_X(!pullout.isNull(), "MeshSelectorItem", "Original pullout sprite is not registered");
    }
}

void MeshSelectorItem::setHorizontal(bool horizontal) {
    if (m_horizontal == horizontal) {
        return;
    }
    m_horizontal = horizontal;
    update();
    Q_EMIT horizontalChanged();
}

void MeshSelectorItem::paint(QPainter* painter) {
    IconButtonItem::paint(painter);
    painter->save();
    painter->setOpacity(1);
    painter->drawImage(QPoint(0, 0), m_pullouts[m_horizontal ? 0 : 1]);
    painter->restore();
}

}
