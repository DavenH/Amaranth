#include <QPainter>
#include <QPainterPathStroker>

#include <UI/Presentation/HSliderPresentation.h>

#include "VertexPropertiesItem.h"

namespace CycleQt {
namespace {

QVariantList nativeRects(const std::array<juce::Rectangle<int>, Vertex::numElements>& rectangles) {
    QVariantList result;
    for (const auto& bounds : rectangles) {
        result.append(QRectF(bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight()));
    }
    return result;
}

QRectF nativeRect(const juce::Rectangle<int>& bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

}

VertexPropertiesItem::VertexPropertiesItem(QQuickItem* parent) :
        QQuickPaintedItem (parent) {
    setAcceptedMouseButtons(Qt::NoButton);
    setOpaquePainting(true);
    setClip(true);
}

QVariantList VertexPropertiesItem::sliderRects() const {
    return nativeRects(m_layout.scalarRects);
}

QVariantList VertexPropertiesItem::guideRects() const {
    return nativeRects(m_layout.guideRects);
}

QVariantList VertexPropertiesItem::gainRects() const {
    return nativeRects(m_layout.gainRects);
}

QVariantList VertexPropertiesItem::displayOrder() const {
    QVariantList result;
    for (int dimension : VertexPropertiesPresentation::displayOrder) {
        result.append(dimension);
    }
    return result;
}

QColor VertexPropertiesItem::sliderColor() const {
    return QColor::fromRgba(HSliderPresentation::defaultColour().getARGB());
}

void VertexPropertiesItem::setComponentCaption(const QString& caption) {
    if (m_componentCaption == caption) {
        return;
    }
    m_componentCaption = caption;
    refreshLabels();
    update();
    Q_EMIT componentCaptionChanged();
}

void VertexPropertiesItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshLayout();
    }
}

void VertexPropertiesItem::refreshLayout() {
    m_layout = width() > 0 && height() > 0
            ? VertexPropertiesPresentation::layout(int(width()), int(height()))
            : VertexPropertiesPresentation::Layout {};
    refreshLabels();
    const auto bounds = m_layout.componentOutline;
    QPainterPath outline;
    if (!bounds.isEmpty()) {
        outline.addRect(QRectF(bounds.getX() + 0.5, bounds.getY() + 0.5,
                              bounds.getWidth() - 1, bounds.getHeight() - 1));
    }
    QPainterPathStroker stroke;
    stroke.setWidth(1);
    stroke.setJoinStyle(Qt::MiterJoin);
    m_componentOutline = stroke.createStroke(outline);
    update();
    Q_EMIT layoutChanged();
}

void VertexPropertiesItem::refreshLabels() {
    const auto measure = [](const juce::String& text) {
        return float(NativeControlText::layout(QString::fromUtf8(text.toRawUTF8()),
                NativeControlText::compactCaptionHeight).metrics.advance);
    };
    m_labels = VertexPropertiesPresentation::labels(m_layout, juce::String(m_componentCaption.toStdString()), measure);
    const auto& time = m_layout.scalarRects[Vertex::Time];
    const auto& guide = m_layout.guideRects[Vertex::Red];
    const auto& gain = m_layout.gainRects[Vertex::Red];
    const auto guideArea = guide.getUnion(gain);
    const int headingHeight = qMax(0, time.getY() - 4);
    m_labelBounds = {{
        { qreal(time.getX()), 2, qreal(time.getWidth()), qreal(headingHeight) },
        nativeRect(m_layout.componentOutline).adjusted(4, 0, -4, 0),
        { qreal(guideArea.getX()), 2, qreal(guideArea.getWidth()), qreal(headingHeight) },
        { qreal(guide.getX()), qreal(time.getY()), qreal(guide.getWidth()), qreal(time.getHeight()) },
        { qreal(gain.getX()), qreal(time.getY()), qreal(gain.getWidth()), qreal(time.getHeight()) }
    }};
    if (measure(m_labels.guideTop.value) > guideArea.getWidth()) {
        m_labels.guideTop.value = "Guide";
    }
    if (measure(m_labels.guideBottom.value) > guide.getWidth()) {
        m_labels.guideBottom.value = "CV";
    }
    if (measure(m_labels.gain.value) > gain.getWidth()) {
        m_labels.gain.value = "gn";
    }
}

void VertexPropertiesItem::paint(QPainter* painter) {
    painter->fillRect(boundingRect(), QColor::fromRgba(VertexPropertiesPresentation::background().getARGB()));
    if (width() <= 0 || height() <= 0) {
        return;
    }
    const std::array<const VertexPropertiesPresentation::Text*, 5> labels {
        &m_labels.title, &m_labels.component, &m_labels.guideTop, &m_labels.guideBottom, &m_labels.gain
    };
    const auto ink = QColor::fromRgbF(0.65, 0.65, 0.65);
    painter->setRenderHint(QPainter::TextAntialiasing);
    for (std::size_t index = 0; index < labels.size(); ++index) {
        m_textCache[index].drawAligned(*painter, QString::fromUtf8(labels[index]->value.toRawUTF8()),
                m_labelBounds[index], compactTextHeight(), ink, index == 1 ? Qt::AlignRight : Qt::AlignHCenter,
                NativeControlText::Face::Small, 1);
    }
    painter->fillPath(m_componentOutline, Qt::black);
}

}
