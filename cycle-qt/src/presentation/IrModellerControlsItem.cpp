#include <array>

#include <QPainter>
#include <QPainterPath>
#include <QPoint>

#include <UI/Presentation/HSliderPresentation.h>

#include "IrModellerControlsItem.h"

namespace CycleQt {
namespace {
    namespace Presentation = IrModellerPresentation;

    template<typename T>
    QRectF nativeRect(const juce::Rectangle<T>& bounds) {
        return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
    }

    template<typename Rectangles>
    QVariantList nativeRects(const Rectangles& rectangles) {
        QVariantList result;
        for (const auto& bounds : rectangles) {
            result.append(nativeRect(bounds));
        }
        return result;
    }

    void drawOutline(QPainter& painter, const PanelControlsPresentation::Outline& outline) {
        QPainterPath path;
        path.addRoundedRect(nativeRect(outline.bounds), outline.cornerRadius, outline.cornerRadius);
        painter.strokePath(path, QPen(QColor::fromRgba(outline.ink.getARGB()), outline.thickness));
    }
}

IrModellerControlsItem::IrModellerControlsItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_background      (QStringLiteral(":/cycle-native/resources/cycle-v1/blackground.png")) {
    setImplicitWidth(64);
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
    setOpaquePainting(true);
    Q_ASSERT_X(!m_background.isNull(), "IrModellerControlsItem", "Original Cycle blackground is not registered");

    for (int index = 0; index < int(m_frame.parameters.size()); ++index) {
        const auto spec = Presentation::parameter(index, 64);
        m_captions.append(QString::fromUtf8(spec.caption.toRawUTF8()));
        m_parameterLabels.append(QString::fromUtf8(spec.hint.toRawUTF8()));
    }
    const std::array<Presentation::Action, 5> actions {
        Presentation::Action::Enable, Presentation::Action::ZoomAttack, Presentation::Action::ZoomFull,
        Presentation::Action::LoadWave, Presentation::Action::UnloadWave
    };
    for (const auto action : actions) {
        const auto spec = Presentation::action(action);
        m_actionCells.append(QPoint(spec.iconX, spec.iconY));
        m_actionHints.append(QString::fromUtf8(spec.hint));
    }
}

void IrModellerControlsItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshLayout();
    }
}

void IrModellerControlsItem::refreshLayout() {
    m_frame = width() > 0 && height() > 0 ? Presentation::frame(int(width()), int(height())) : Presentation::IRFrame {};
    update();
    Q_EMIT layoutChanged();
}

QRectF IrModellerControlsItem::enableRect() const {
    return nativeRect(m_frame.enable);
}

QRectF IrModellerControlsItem::meshChooserRect() const {
    return nativeRect(m_frame.meshChooser);
}

QVariantList IrModellerControlsItem::zoomRects() const {
    return nativeRects(m_frame.zoom);
}

QVariantList IrModellerControlsItem::waveRects() const {
    return nativeRects(m_frame.wave);
}

QVariantList IrModellerControlsItem::sliderRects() const {
    return nativeRects(m_frame.parameters);
}

QColor IrModellerControlsItem::sliderColor() {
    return QColor::fromRgba(HSliderPresentation::defaultColour().getARGB());
}

void IrModellerControlsItem::paint(QPainter* painter) {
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
    drawOutline(*painter, m_frame.outlines[0]);
    if (!m_frame.zoomCollapsed) {
        drawOutline(*painter, m_frame.outlines[1]);
    }
    if (!m_frame.waveCollapsed) {
        drawOutline(*painter, m_frame.outlines[2]);
    }
    painter->restore();
}

}
