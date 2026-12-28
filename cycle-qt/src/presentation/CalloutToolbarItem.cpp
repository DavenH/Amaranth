#include <utility>

#include <QPainter>
#include <QPointer>
#include <QVariantMap>

#include "CalloutToolbarItem.h"

namespace CycleQt {
namespace {

QRectF nativeRect(const juce::Rectangle<int>& bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

}

CalloutToolbarItem::CalloutToolbarItem(Spec spec, QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_spec            (std::move(spec))
    ,   m_atlas           (QStringLiteral(":/cycle-native/resources/cycle-v1/icons.png"))
    ,   m_popup           (CalloutPresentation::popup(m_spec.slots, false)) {
    setAcceptedMouseButtons(Qt::NoButton);
    setOpaquePainting(m_spec.paintBackground);
    setClip(true);
    if (m_spec.paintBackground) {
        m_background.load(QStringLiteral(":/cycle-native/resources/cycle-v1/blackground.png"));
        Q_ASSERT(!m_background.isNull());
    }
    m_callout.icons = m_popup.icons;
    m_hideTimer.setSingleShot(true);
    connect(&m_hideTimer, &QTimer::timeout, this, [this] { apply(CalloutPresentation::Event::HideTimeout); });
    Q_ASSERT(!m_atlas.isNull());
}

QRectF CalloutToolbarItem::captionRect() const {
    const auto caption = GeneralControlsPresentation::caption(m_frame, m_spec.cluster, int(width()));
    auto rect = nativeRect(caption.clip);
    const qreal halfWidth = qMin(caption.baselineCentre.x - rect.left(), rect.right() - caption.baselineCentre.x);
    rect.setLeft(caption.baselineCentre.x - qMax(0., halfWidth));
    rect.setWidth(2 * qMax(0., halfWidth));
    rect.setTop(qMax(0., rect.bottom() - 15));
    return rect;
}

QRectF CalloutToolbarItem::calloutRect() const {
    const auto index = std::size_t(m_spec.cluster);
    return m_frame.callouts.size() > index ? nativeRect(m_frame.callouts[index]) : QRectF {};
}

QPointF CalloutToolbarItem::popupOffset() const { return { qreal(m_popup.offset.x), qreal(m_popup.offset.y) }; }
QSizeF CalloutToolbarItem::popupSize() const { return { qreal(m_popup.size.x), qreal(m_popup.size.y) }; }

QVariantList CalloutToolbarItem::buttons() const {
    QVariantList result;
    for (const auto& button : m_spec.buttons) {
        result.push_back(QVariantMap {
            { "cell", QPoint(button.cell.x, button.cell.y) }, { "help", QString::fromLatin1(button.help) },
            { "keys", QString::fromLatin1(button.keys) }
        });
    }
    return result;
}

QRectF CalloutToolbarItem::inlineButtonRect(int index) const {
    return juce::isPositiveAndBelow(index, int(m_callout.icons.size()))
            ? nativeRect(m_callout.icons[std::size_t(index)]).translated(calloutRect().topLeft()) : QRectF {};
}

QRectF CalloutToolbarItem::popupButtonRect(int index) const {
    return juce::isPositiveAndBelow(index, int(m_popup.icons.size()))
            ? nativeRect(m_popup.icons[std::size_t(index)]) : QRectF {};
}

void CalloutToolbarItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        refreshLayout();
    }
}

void CalloutToolbarItem::refreshLayout() {
    m_frame = GeneralControlsPresentation::frame(int(width()), int(height()));
    const auto bounds = calloutRect();
    m_callout = CalloutPresentation::frame(int(bounds.width()), int(bounds.height()), true, false, m_callout.icons);
    const bool closing = !m_callout.retracted && m_interaction.visible;
    if (!m_callout.retracted) {
        m_interaction = {};
        m_hideTimer.stop();
    }
    update();
    const QPointer<CalloutToolbarItem> alive(this);
    Q_EMIT layoutChanged();
    if (alive && closing) {
        Q_EMIT popupVisibleChanged();
    }
}

void CalloutToolbarItem::triggerEntered() {
    if (collapsed()) {
        apply(CalloutPresentation::Event::TriggerEntered);
    }
}

void CalloutToolbarItem::triggerExited() { apply(CalloutPresentation::Event::TriggerExited); }
void CalloutToolbarItem::popupEntered() { apply(CalloutPresentation::Event::PopupEntered); }
void CalloutToolbarItem::popupExited() { apply(CalloutPresentation::Event::PopupExited); }
void CalloutToolbarItem::closePopup() { apply(CalloutPresentation::Event::Closed); }

void CalloutToolbarItem::apply(CalloutPresentation::Event event) {
    const bool previous = m_interaction.visible;
    m_interaction = CalloutPresentation::update(m_interaction, event);
    if (event == CalloutPresentation::Event::TriggerEntered) {
        m_callout.icons = m_popup.icons;
        update();
    }
    if (m_interaction.hidePending) {
        m_hideTimer.start(CalloutPresentation::hideDelayMs);
    } else {
        m_hideTimer.stop();
    }
    if (previous != m_interaction.visible) {
        Q_EMIT popupVisibleChanged();
    }
}

void CalloutToolbarItem::paint(QPainter* painter) {
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    if (m_spec.paintBackground) {
        painter->drawImage(boundingRect(), m_background);
    }
    const auto bounds = calloutRect();
    if (bounds.isEmpty() || m_callout.icons.empty()) {
        return;
    }
    if (collapsed()) {
        const auto base = m_spec.triggerCell;
        const auto overlay = CalloutPresentation::pulloutCell(false);
        painter->drawImage(bounds.topLeft(), m_atlas, QRect(base.x * 24, base.y * 24, 24, 24));
        painter->drawImage(bounds.topLeft(), m_atlas, QRect(overlay.x * 24, overlay.y * 24, 24, 24));
    }
}

}
