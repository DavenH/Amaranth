#include <QLinearGradient>
#include <QPainter>

#include <UI/Presentation/PopupMenuPresentation.h>

#include "PopupMenuBackgroundItem.h"

namespace CycleQt {
namespace {

QColor nativeColour(juce::Colour colour) {
    return QColor::fromRgba(colour.getARGB());
}

}

PopupMenuBackgroundItem::PopupMenuBackgroundItem(QQuickItem* parent) :
        QQuickPaintedItem (parent) {
    setAcceptedMouseButtons(Qt::NoButton);
    setOpaquePainting(true);
}

void PopupMenuBackgroundItem::setHorizontal(bool horizontal) {
    if (m_horizontal != horizontal) {
        m_horizontal = horizontal;
        update();
        Q_EMIT styleChanged();
    }
}

void PopupMenuBackgroundItem::paint(QPainter* painter) {
    const auto frame = PopupMenuPresentation::background(int(width()), int(height()), m_horizontal);
    painter->fillRect(boundingRect(), nativeColour(frame.fill));
    for (int y = 0; y < frame.bounds.getHeight(); y += frame.stripeStep) {
        painter->fillRect(0, y, frame.bounds.getWidth(), 1, nativeColour(frame.stripe));
    }
    QLinearGradient gradient(QPointF(frame.border.point1.x, frame.border.point1.y),
            QPointF(frame.border.point2.x, frame.border.point2.y));
    for (int index = 0; index < frame.border.getNumColours(); ++index) {
        gradient.setColorAt(frame.border.getColourPosition(index), nativeColour(frame.border.getColour(index)));
    }
    painter->setPen(QPen(QBrush(gradient), 1));
    painter->setBrush(Qt::NoBrush);
    painter->drawRect(QRectF(0.5, 0.5, width() - 1, height() - 1));
}

}
