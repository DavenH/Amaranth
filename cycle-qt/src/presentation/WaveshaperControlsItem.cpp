#include <iterator>

#include <QPainter>

#include "WaveshaperControlsItem.h"

namespace CycleQt {
namespace {
    QRectF nativeRect(const juce::Rectangle<int>& bounds) {
        return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
    }
}

WaveshaperControlsItem::WaveshaperControlsItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_background      (QStringLiteral(":/cycle-native/resources/cycle-v1/blackground.png")) {
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
    setOpaquePainting(true);
    for (int selectedId = 1; selectedId < int(std::size(WaveshaperPresentation::oversampFactors)); ++selectedId) {
        m_oversampleChoices.append(QString::number(WaveshaperPresentation::oversampleFactorForSelectedId(selectedId)));
    }
}

void WaveshaperControlsItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshLayout();
    }
}

void WaveshaperControlsItem::refreshLayout() {
    const int stripWidth = int(width());
    const int stripHeight = int(height());
    // QML assigns dimensions separately; empty interim sizes must not collapse newly expanded knobs.
    if (stripWidth <= 0 || stripHeight <= 0) {
        return;
    }
    const auto slots = WaveshaperPresentation::stripSlots(m_frame.knobsCollapsed);
    const auto strip = ControlsStripPresentation::frame(stripWidth, stripHeight, slots.data(), slots.size());
    m_frame = WaveshaperPresentation::frame(stripWidth, stripHeight, strip, {});
    m_captions.clear();
    for (int index = 0; index < int(m_frame.knobs.size()); ++index) {
        const auto spec = WaveshaperPresentation::knob(index, stripWidth);
        m_captions.append(QString::fromUtf8(spec.caption.toRawUTF8()));
    }
    update();
    Q_EMIT layoutChanged();
}

QVariantList WaveshaperControlsItem::knobRects() const {
    QVariantList result;
    for (const auto& bounds : m_frame.knobs) {
        result.append(nativeRect(bounds));
    }
    return result;
}

QRectF WaveshaperControlsItem::enableRect() const {
    return nativeRect(m_frame.enable);
}

QRectF WaveshaperControlsItem::selectorRect() const {
    return nativeRect(m_frame.selector);
}

QRectF WaveshaperControlsItem::oversampleRect() const {
    return nativeRect(m_frame.oversampleBox);
}

QString WaveshaperControlsItem::oversampleCaption() const { // NOLINT(readability-convert-member-functions-to-static)
    return QString::fromLatin1(WaveshaperPresentation::style(0.f).oversampleCaption);
}

QRectF WaveshaperControlsItem::oversampleLabelRect() const {
    return nativeRect(m_frame.oversampleLabel);
}

int WaveshaperControlsItem::selectedIndex(int factor) {
    return WaveshaperPresentation::oversampleSelectedIdForFactor(factor) - 1;
}

int WaveshaperControlsItem::factorAt(int index) const {
    const int selectedId = index >= 0 && index < m_oversampleChoices.size() ? index + 1 : 0;
    return WaveshaperPresentation::oversampleFactorForSelectedId(selectedId);
}

void WaveshaperControlsItem::paint(QPainter* painter) {
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->setOpacity(1);
    // Waveshaper's ControlsPanel has the stretched blackground asset, with no bands or gradient overlay.
    painter->drawImage(boundingRect(), m_background);
    painter->restore();
}

}
