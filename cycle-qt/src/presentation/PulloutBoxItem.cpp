#include <QLinearGradient>
#include <QPainter>

#include <UI/Presentation/CalloutPresentation.h>

#include "PulloutBoxItem.h"

namespace CycleQt {

PulloutBoxItem::PulloutBoxItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::NoButton);
}

void PulloutBoxItem::setHorizontal(bool horizontal) {
    if (m_horizontal != horizontal) {
        m_horizontal = horizontal;
        update();
        Q_EMIT styleChanged();
    }
}

void PulloutBoxItem::paint(QPainter* painter) {
    const auto frame = CalloutPresentation::popupStyle(int(width()), int(height()), m_horizontal);
    painter->fillRect(boundingRect(), QColor::fromRgba(frame.fill.getARGB()));
    QLinearGradient gradient(QPointF(frame.border.point1.x, frame.border.point1.y),
            QPointF(frame.border.point2.x, frame.border.point2.y));
    for (int index = 0; index < frame.border.getNumColours(); ++index) {
        gradient.setColorAt(frame.border.getColourPosition(index), QColor::fromRgba(frame.border.getColour(index).getARGB()));
    }
    for (const auto& edge : frame.edges) {
        const QRectF bounds(edge.getStartX(), edge.getStartY(),
                edge.isVertical() ? 1 : edge.getEndX() - edge.getStartX(),
                edge.isVertical() ? edge.getEndY() - edge.getStartY() : 1);
        painter->fillRect(bounds, gradient);
    }
}

}
