#include <cmath>
#include <limits>

#include <QPainter>

#include <UI/Presentation/MorphSliderPresentation.h>

#include "MorphSliderItem.h"

namespace CycleQt {

MorphSliderItem::MorphSliderItem(QQuickItem* parent) :
        HSliderItem (parent) {
    const QImage atlas(QStringLiteral(":/cycle-native/resources/cycle-v1/icons.png"));
    m_eye = atlas.copy(3 * 24, 7 * 24, 24, 24);
    Q_ASSERT_X(!m_eye.isNull(), "MorphSliderItem", "Original Cycle eye atlas cell is not registered");
}

void MorphSliderItem::setDepth(double depth) {
    if (!std::isfinite(depth) || m_depth == depth) {
        return;
    }
    m_depth = depth;
    update();
    Q_EMIT depthChanged();
}

double MorphSliderItem::depthFromPointer(float x) const {
    return MorphSliderPresentation::depthFromPointer(x, float(width()), value());
}

void MorphSliderItem::paint(QPainter* painter) {
    paintFirst(painter);
    paintDepth(painter);
    paintSecond(painter);
}

void MorphSliderItem::paintDepth(QPainter* painter) {
    constexpr int largest = std::numeric_limits<int>::max();
    if (!std::isfinite(width()) || !std::isfinite(height()) || width() < 1 || height() < 1
            || width() >= largest || height() >= largest) {
        return;
    }
    HSliderPresentation::Input input;
    input.width = int(width());
    input.height = int(height());
    input.horizontal = orientation() == Qt::Horizontal;
    input.value = value();
    input.maximum = maximum();
    if (!HSliderPresentation::hasDefinedPosition(input)) {
        return;
    }
    const auto pass = MorphSliderPresentation::overlay(input, float(m_depth), { m_eye.width(), m_eye.height() });
    const auto& bounds = pass.bounds;
    if (bounds.isEmpty()) {
        return;
    }
    const QRect clip(bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight());
    painter->save();
    painter->setClipRect(QRect(0, 0, input.width, input.height), Qt::IntersectClip);
    painter->fillRect(clip, QColor(pass.ink.getRed(), pass.ink.getGreen(), pass.ink.getBlue(), pass.ink.getAlpha()));
    painter->setClipRect(clip, Qt::IntersectClip);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->setOpacity(pass.ink.getFloatAlpha());
    painter->drawImage(QPoint(pass.eyePosition.x, pass.eyePosition.y), m_eye);
    painter->restore();
}

}
