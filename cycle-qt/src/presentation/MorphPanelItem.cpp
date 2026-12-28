#include <QLineF>
#include <QPainter>
#include <QRadialGradient>

#include "MorphPanelItem.h"

namespace CycleQt {
namespace {
    QRectF nativeRect(const juce::Rectangle<int>& bounds) {
        return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
    }

    QColor nativeColour(juce::Colour colour) {
        return QColor::fromRgba(colour.getARGB());
    }

    void drawTitle(QPainter& painter, NativeControlText::FittedText& cache, const QString& title, const QRectF& bounds) {
        cache.drawAligned(painter, title, bounds, NativeControlText::compactCaptionHeight,
                QColor::fromRgbF(0.65, 0.65, 0.65), Qt::AlignHCenter, NativeControlText::Face::Small, 1);
    }
}

MorphPanelItem::MorphPanelItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_background      (QStringLiteral(":/cycle-native/resources/cycle-v1/blackground.png")) {
    setAcceptedMouseButtons(Qt::NoButton);
}

void MorphPanelItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        m_layout = MorphPanelPresentation::layout(int(next.width()), int(next.height()));
        update();
        Q_EMIT layoutChanged();
    }
}

QVariantList MorphPanelItem::sliderRects() const {
    QVariantList result;
    for (const auto& bounds : m_layout.sliders) {
        result.append(nativeRect(bounds));
    }
    return result;
}

QVariantList MorphPanelItem::calloutRects() const {
    QVariantList result;
    for (const auto& bounds : m_layout.callouts) {
        result.append(nativeRect(bounds));
    }
    return result;
}

QRectF MorphPanelItem::cubeRect() const {
    return nativeRect(m_layout.cube);
}

void MorphPanelItem::paint(QPainter* painter) {
    if (width() <= 0 || height() <= 0) {
        return;
    }
    painter->drawImage(boundingRect(), m_background);
    const auto& backdrop = m_layout.backdrop;
    const QPointF centre(backdrop.centre.x, backdrop.centre.y);
    const QPointF edge(backdrop.edge.x, backdrop.edge.y);
    QRadialGradient gradient(centre, QLineF(centre, edge).length());
    gradient.setColorAt(0, nativeColour(backdrop.inner));
    gradient.setColorAt(1, nativeColour(backdrop.outer));
    painter->fillRect(nativeRect(backdrop.bounds), gradient);
    for (const auto& rule : m_layout.rules) {
        const auto rect = nativeRect(rule.bounds);
        painter->fillRect(rect, nativeColour(rule.fill));
        painter->setPen(QPen(nativeColour(rule.outline), 1));
        painter->drawRect(rect.adjusted(0.5, 0.5, -0.5, -0.5));
    }
    const auto& slider = m_layout.sliders.front();
    drawTitle(*painter, m_textCache[0], QStringLiteral("morph Position"),
            { qreal(slider.getX()), 1, qreal(slider.getWidth()), qreal(qMax(0, slider.getY() - 3)) });
    const std::array<QString, 3> titles { QStringLiteral("x axis"), QStringLiteral("cube range"), QStringLiteral("link") };
    for (std::size_t index = 0; index < titles.size(); ++index) {
        const auto& callout = m_layout.callouts[index];
        drawTitle(*painter, m_textCache[index + 1], titles[index],
                { qreal(callout.getX()), qreal(callout.getY() - 20), 3 * MorphPanelPresentation::iconSize, 20 });
    }
}

}
