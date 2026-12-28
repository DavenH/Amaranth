#include <QLineF>
#include <QPainter>

#include <UI/Presentation/ConsolePresentation.h>

#include "ConsoleItem.h"

namespace CycleQt {
namespace {

QRectF nativeRect(juce::Rectangle<int> bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

QColor nativeColour(juce::Colour colour) {
    return QColor::fromRgba(colour.getARGB());
}

}

ConsoleItem::ConsoleItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_mouseParts      (QStringLiteral(":/cycle-native/resources/cycle-v1/mouseparts2.png")) {
    setAcceptedMouseButtons(Qt::NoButton);
    setAcceptHoverEvents(false);
    setAcceptTouchEvents(false);
    setActiveFocusOnTab(false);
    setFocus(false);
    setClip(true);
    setOpaquePainting(true);
}

void ConsoleItem::setModel(ConsoleModel* model) {
    if (m_model == model) {
        return;
    }
    Q_ASSERT(model == nullptr || model->thread() == thread());
    if (m_model != nullptr) {
        disconnect(m_model, nullptr, this, nullptr);
    }
    m_model = model;
    if (m_model != nullptr) {
        connect(m_model, &ConsoleModel::presentationChanged, this, &ConsoleItem::synchronizeSnapshot);
        connect(m_model, &ConsoleModel::urgentUpdateRequested, this, [this] {
            update();
        });
        connect(m_model, &QObject::destroyed, this, [this] {
            m_model = nullptr;
            synchronizeSnapshot();
            Q_EMIT modelChanged();
        });
    }
    synchronizeSnapshot();
    Q_EMIT modelChanged();
}

void ConsoleItem::synchronizeSnapshot() {
    m_snapshot = m_model != nullptr ? m_model->snapshot() : nullptr;
    update();
}

QRectF ConsoleItem::messageRect() const {
    return nativeRect(ConsolePresentation::frame(int(width()), int(height()), {}).message);
}

QRectF ConsoleItem::keysRect() const {
    return nativeRect(ConsolePresentation::frame(int(width()), int(height()), {}).keys);
}

void ConsoleItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        Q_EMIT textLayoutChanged();
    }
}

void ConsoleItem::paint(QPainter* painter) {
    // Qt blocks GUI mutation while synchronizing a painted item; rendering never reads the model.
    const auto held = m_snapshot;
    const ConsoleState::Snapshot empty;
    const auto& snapshot = held != nullptr ? *held : empty;
    const auto frame = ConsolePresentation::frame(int(width()), int(height()), snapshot);
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->setOpacity(1);
    painter->fillRect(boundingRect(), nativeColour(frame.background));
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(QPen(nativeColour(frame.dividerInk), 1, Qt::SolidLine, Qt::FlatCap));
    const auto start = frame.divider.getStart();
    const auto end = frame.divider.getEnd();
    painter->drawLine(QLineF(start.x, start.y, end.x, end.y));
    painter->setOpacity(frame.mouseOpacity);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, false);
    for (const auto& part : frame.mouseParts) {
        painter->drawImage(nativeRect(part.destination), m_mouseParts, nativeRect(part.source));
    }
    painter->restore();
}

}
