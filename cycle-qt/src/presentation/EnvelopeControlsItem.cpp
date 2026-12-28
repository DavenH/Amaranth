#include <array>

#include <QPainter>
#include <QPainterPath>
#include <QPoint>

#include "EnvelopeControlsItem.h"

namespace CycleQt {
namespace {

namespace Presentation = EnvelopeControlsPresentation;

template<typename T>
QRectF nativeRect(const juce::Rectangle<T>& bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

void drawOutline(QPainter& painter, const PanelControlsPresentation::Outline& outline) {
    QPainterPath path;
    path.addRoundedRect(nativeRect(outline.bounds), outline.cornerRadius, outline.cornerRadius);
    painter.strokePath(path, QPen(QColor::fromRgba(outline.ink.getARGB()), outline.thickness));
}

}

EnvelopeControlsItem::EnvelopeControlsItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_background      (QStringLiteral(":/cycle-native/resources/cycle-v1/blackground.png")) {
    setImplicitWidth(64);
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
    setOpaquePainting(true);
    Q_ASSERT_X(!m_background.isNull(), "EnvelopeControlsItem", "Original Cycle blackground is not registered");

    const std::array<Presentation::Action, 6> actions {
        Presentation::Action::Enable, Presentation::Action::AddLayer,
        Presentation::Action::RemoveLayer, Presentation::Action::Configuration,
        Presentation::Action::Loop, Presentation::Action::Sustain
    };
    for (const auto action : actions) {
        const auto spec = Presentation::action(action);
        m_actionCells.append(QPoint(spec.iconCell.x, spec.iconCell.y));
        m_actionHints.append(QString::fromUtf8(spec.hint));
    }
}

void EnvelopeControlsItem::setLayerSelectorVisible(bool visible) {
    if (visible == m_layerSelectorVisible) {
        return;
    }
    m_layerSelectorVisible = visible;
    refreshLayout();
    Q_EMIT layerSelectorVisibleChanged();
}

void EnvelopeControlsItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshLayout();
    }
}

void EnvelopeControlsItem::refreshLayout() {
    m_frame = width() > 0 && height() > 0 ? Presentation::frame(int(width()), int(height()), m_layerSelectorVisible)
                                        : Presentation::Frame {};
    update();
    Q_EMIT layoutChanged();
}

QRectF EnvelopeControlsItem::enableRect() const {
    return nativeRect(m_frame.enable);
}

QRectF EnvelopeControlsItem::meshChooserRect() const {
    return nativeRect(m_frame.meshChooser);
}

QRectF EnvelopeControlsItem::groupSelectorRect() const {
    return nativeRect(m_frame.groupSelector);
}

QVariantList EnvelopeControlsItem::groupRects() const {
    QVariantList result;
    for (const auto& bounds : m_frame.groups) {
        result.append(nativeRect(bounds));
    }
    return result;
}

QVariantList EnvelopeControlsItem::loopRects() const {
    QVariantList result;
    for (const auto& bounds : m_frame.loops) {
        result.append(nativeRect(bounds));
    }
    return result;
}

QRectF EnvelopeControlsItem::addLayerRect() const {
    return nativeRect(m_frame.addLayer);
}

QRectF EnvelopeControlsItem::removeLayerRect() const {
    return nativeRect(m_frame.removeLayer);
}

QRectF EnvelopeControlsItem::layerSelectorRect() const {
    return nativeRect(m_frame.layerSelector);
}

QRectF EnvelopeControlsItem::layerNextRect() const {
    return nativeRect(m_frame.layerNext);
}

QRectF EnvelopeControlsItem::layerPreviousRect() const {
    return nativeRect(m_frame.layerPrevious);
}

QRectF EnvelopeControlsItem::configurationRect() const {
    return nativeRect(m_frame.configuration);
}

QRectF EnvelopeControlsItem::configurationPulloutRect() const {
    return nativeRect(m_frame.configurationPullout);
}

QRect EnvelopeControlsItem::configurationPulloutSource() {
    return nativeRect(Presentation::configurationPulloutSource()).toRect();
}

void EnvelopeControlsItem::paint(QPainter* painter) {
    if (m_frame.bounds.isEmpty()) {
        return;
    }
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->setOpacity(1);
    painter->fillRect(boundingRect(), Qt::black);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(boundingRect(), m_background);
    painter->setRenderHint(QPainter::Antialiasing);
    for (const auto& outline : m_frame.outlines) {
        if (!outline.bounds.isEmpty()) {
            drawOutline(*painter, outline);
        }
    }
    painter->restore();
}

}
