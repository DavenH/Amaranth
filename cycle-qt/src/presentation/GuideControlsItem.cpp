#include <QPainter>
#include <QPainterPath>

#include "GuideControlsItem.h"

namespace CycleQt {
namespace {

template<typename T>
QRectF nativeRect(const juce::Rectangle<T>& bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

void drawOutline(QPainter& painter, const juce::Rectangle<int>& bounds) {
    const auto outline = PanelControlsPresentation::outline(bounds);
    QPainterPath path;
    path.addRoundedRect(nativeRect(outline.bounds), outline.cornerRadius, outline.cornerRadius);
    painter.strokePath(path, QPen(QColor::fromRgba(outline.ink.getARGB()), outline.thickness));
}

}

GuideControlsItem::GuideControlsItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_background      (QStringLiteral(":/cycle-native/resources/cycle-v1/blackground.png")) {
    setImplicitWidth(64);
    setAcceptedMouseButtons(Qt::NoButton);
    setOpaquePainting(true);
    setClip(true);
    Q_ASSERT_X(!m_background.isNull(), "GuideControlsItem", "Original Cycle blackground is not registered");
}

QRectF GuideControlsItem::selectorRect() const {
    return nativeRect(m_frame.layerSelector);
}

QVariantList GuideControlsItem::sliderRects() const {
    QVariantList result;
    for (const auto& bounds : m_frame.frame.sliders) {
        result.append(nativeRect(bounds));
    }
    return result;
}

QVariantList GuideControlsItem::sliderStyles() const {
    QVariantList result;
    for (const auto& slider : GuideCurvePresentation::sliders()) {
        result.append(QVariantMap {
            { "name", QString::fromStdString(slider.name.toStdString()) },
            { "hint", QString::fromStdString(slider.hint.toStdString()) },
            { "colour", QColor::fromRgba(slider.colour.getARGB()) },
            { "minimum", slider.minimum }, { "maximum", slider.maximum }, { "interval", slider.interval }
        });
    }
    return result;
}

QRectF GuideControlsItem::membershipRect() const {
    return m_frame.frame.rightItems.empty() ? QRectF {} : nativeRect(m_frame.frame.rightItems.front());
}

QRectF GuideControlsItem::addLayerRect() const {
    return nativeRect(m_frame.membership.first);
}

QRectF GuideControlsItem::removeLayerRect() const {
    return nativeRect(m_frame.membership.second);
}

QVariantList GuideControlsItem::membershipStyles() const {
    // LayerAddRemover's original atlas cells and GuideCurvePanel layer caption.
    return {
        QVariantMap { { "iconCell", QPoint(4, 7) }, { "hint", tr("Add Guide Curve") } },
        QVariantMap { { "iconCell", QPoint(5, 7) }, { "hint", tr("Remove Guide Curve") } }
    };
}

QRectF GuideControlsItem::meshSelectorRect() const {
    return nativeRect(m_frame.frame.meshSelector);
}

void GuideControlsItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshLayout();
    }
}

void GuideControlsItem::refreshLayout() {
    m_frame = width() > 0 && height() > 0 ? GuideCurvePresentation::controls(int(width()), int(height()))
                                        : GuideCurvePresentation::Controls {};
    update();
    Q_EMIT layoutChanged();
}

void GuideControlsItem::paint(QPainter* painter) {
    if (m_frame.frame.bounds.isEmpty()) {
        return;
    }
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->fillRect(boundingRect(), Qt::black);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(boundingRect(), m_background);
    painter->setRenderHint(QPainter::Antialiasing);
    drawOutline(*painter, m_frame.layerSelector);
    if (!m_frame.frame.rightItems.empty()) {
        drawOutline(*painter, m_frame.frame.rightItems.front());
    }
    painter->restore();
}

}
