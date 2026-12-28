#include <QPainter>
#include <QPointer>

#include <UI/Presentation/UnisonPresentation.h>

#include "UnisonRowItem.h"

namespace CycleQt {
namespace {
    QRectF nativeRect(const juce::Rectangle<int>& bounds) {
        return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
    }
}

UnisonRowItem::UnisonRowItem(QQuickItem* parent) :
        EffectRowItem(UnisonPresentation::minTitleSize, parent) {
}

void UnisonRowItem::setGroupMode(bool group) {
    if (m_groupMode == group) {
        return;
    }
    m_groupMode = group;
    const QPointer<UnisonRowItem> alive(this);
    refreshLayout();
    if (alive) {
        Q_EMIT groupModeChanged();
    }
}

void UnisonRowItem::layoutExtras(EffectRowPresentation::Frame& frame) {
    m_modeRect = nativeRect(UnisonPresentation::modeBounds(frame.extraTitle));
    const auto extra = UnisonPresentation::extraRight(frame.remaining, m_groupMode);
    frame.remaining = extra.remaining;
    m_selectorRect = nativeRect(extra.selector);
    m_addRemoveRect = nativeRect(extra.addRemove);
}

void UnisonRowItem::paint(QPainter* painter) {
    EffectRowItem::paint(painter);
    if (m_groupMode) {
        return;
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(QPen(QColor::fromRgba(juce::Colour::greyLevel(0.05f).getARGB()), 1));
    painter->setBrush(Qt::NoBrush);
    for (const auto& bounds : { m_selectorRect, m_addRemoveRect }) {
        painter->drawRoundedRect(bounds.adjusted(-0.5, -0.5, 0.5, 0.5), 2, 2);
    }
    painter->restore();
}

}
