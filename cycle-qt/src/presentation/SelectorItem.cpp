#include <cmath>
#include <utility>

#include <QCursor>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QWheelEvent>

#include <UI/Presentation/IconButtonPresentation.h>

#include "SelectorItem.h"
#include "NativeControlText.h"

namespace CycleQt {
namespace {

QRectF nativeRect(const juce::Rectangle<int>& bounds) {
    return { qreal(bounds.getX()), qreal(bounds.getY()), qreal(bounds.getWidth()), qreal(bounds.getHeight()) };
}

}

SelectorItem::SelectorItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setImplicitWidth(24);
    setImplicitHeight(SelectorPresentation::expandedSize);
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
    setAcceptHoverEvents(true);
    setActiveFocusOnTab(true);
    setCursor(QCursor(Qt::SizeVerCursor));
    setClip(true);
    const QImage atlas(QStringLiteral(":/cycle-native/resources/cycle-v1/icons.png"));
    const auto cell = SelectorPresentation::arrowAtlasCell();
    const auto bounds = IconButtonPresentation::atlasCell(cell.x, cell.y);
    m_arrows = atlas.copy(nativeRect(bounds).toRect());
    Q_ASSERT_X(!m_arrows.isNull(), "SelectorItem", "Original Cycle selector atlas is not registered");
    connect(this, &QQuickItem::enabledChanged, this, [this] {
        if (!isEnabled()) {
            cancelInput();
        }
    });
}

int SelectorItem::previewIndex() const {
    return (m_inputActive ? m_inputCurrent : m_current) + m_state.indexDragged;
}

QRectF SelectorItem::topArrowRect() const { return nativeRect(m_frame.topArrow); }
QRectF SelectorItem::bottomArrowRect() const { return nativeRect(m_frame.bottomArrow); }

void SelectorItem::setCurrentIndex(int current) {
    if (m_current == current) {
        return;
    }
    m_current = current;
    update();
    const QPointer<SelectorItem> alive(this);
    Q_EMIT currentIndexChanged();
    if (alive) {
        Q_EMIT previewChanged();
    }
}

void SelectorItem::setCount(int count) {
    if (m_count == count) {
        return;
    }
    m_count = count;
    update();
    Q_EMIT countChanged();
}

void SelectorItem::setWheelStepThreshold(qreal threshold) {
    if (!std::isfinite(threshold) || threshold <= 0 || m_threshold == threshold) {
        return;
    }
    m_threshold = threshold;
    Q_EMIT wheelStepThresholdChanged();
}

bool SelectorItem::beginInput(bool pointer) {
    const QPointer<SelectorItem> alive(this);
    cancelInput();
    if (!alive || m_count <= 0) {
        return false;
    }
    forceActiveFocus(Qt::MouseFocusReason);
    if (!alive) {
        return false;
    }
    m_inputCurrent = m_current;
    m_inputCount = m_count;
    m_inputActive = true;
    m_dragging = pointer;
    if (pointer) {
        Q_EMIT draggingChanged();
    }
    if (alive) {
        Q_EMIT inputStarted();
    }
    return alive && m_inputActive;
}

void SelectorItem::finishInput(bool submit) {
    if (!m_inputActive) {
        return;
    }
    const auto row = submit ? SelectorInput::release(m_state, m_inputCurrent, m_inputCount) : std::nullopt;
    m_state.indexDragged = 0;
    m_inputActive = false;
    const bool wasDragging = std::exchange(m_dragging, false);
    update();
    const QPointer<SelectorItem> alive(this);
    if (wasDragging) {
        Q_EMIT draggingChanged();
    }
    if (alive) {
        Q_EMIT previewChanged();
    }
    if (alive && row) {
        Q_EMIT selectionRequested(*row);
    }
    if (alive) {
        Q_EMIT inputFinished();
    }
}

void SelectorItem::cancelInput() {
    finishInput(false);
}

bool SelectorItem::previewChangedAndFeedback() {
    update();
    const QPointer<SelectorItem> alive(this);
    Q_EMIT previewChanged();
    if (alive) {
        Q_EMIT feedbackRequested(true);
    }
    return alive && m_inputActive;
}

void SelectorItem::mousePressEvent(QMouseEvent* event) {
    event->accept();
    if (event->button() == Qt::LeftButton) {
        m_pressY = event->position().y();
        beginInput(true);
    } else if (event->button() == Qt::RightButton) {
        const auto position = event->position();
        const QPointer<SelectorItem> alive(this);
        cancelInput();
        if (alive) {
            Q_EMIT menuRequested(position);
        }
    }
}

void SelectorItem::mouseMoveEvent(QMouseEvent* event) {
    if (!m_dragging) {
        event->ignore();
        return;
    }
    event->accept();
    const int distance = juce::roundToInt(float(event->position().y() - m_pressY));
    SelectorInput::drag(m_state, m_inputCurrent, m_inputCount, distance);
    previewChangedAndFeedback();
}

void SelectorItem::mouseReleaseEvent(QMouseEvent* event) {
    event->accept();
    if (event->button() == Qt::LeftButton) {
        finishInput(true);
    }
}

void SelectorItem::mouseUngrabEvent() { cancelInput(); }

void SelectorItem::wheelEvent(QWheelEvent* event) {
    event->accept();
    // Match C1's raw selector delta: unlike its HSlider, it ignores reversed.
    constexpr double legacyUnitsPerAngle = 50.0 / (256.0 * 120.0);
    const auto offset = SelectorInput::wheelOffset(m_state, float(event->angleDelta().y() * legacyUnitsPerAngle),
            event->phase() == Qt::ScrollMomentum, float(m_threshold));
    if (!offset || !beginInput(false)) {
        return;
    }
    SelectorInput::preview(m_state, m_inputCurrent, m_inputCount, *offset);
    if (previewChangedAndFeedback()) {
        finishInput(true);
    }
}

void SelectorItem::keyPressEvent(QKeyEvent* event) {
    int requested = m_current;
    switch (event->key()) {
        case Qt::Key_Up: requested += 1; break;
        case Qt::Key_Down: requested -= 1; break;
        case Qt::Key_Home: requested = 0; break;
        case Qt::Key_End: requested = m_count - 1; break;
        case Qt::Key_Escape:
            event->accept();
            cancelInput();
            return;
        default:
            event->ignore();
            return;
    }
    event->accept();
    if (beginInput(false)) {
        SelectorInput::preview(m_state, m_inputCurrent, m_inputCount, requested - m_inputCurrent);
        finishInput(true);
    }
}

void SelectorItem::focusOutEvent(QFocusEvent* event) {
    QQuickPaintedItem::focusOutEvent(event);
    cancelInput();
}

void SelectorItem::hoverEnterEvent(QHoverEvent* event) {
    QQuickPaintedItem::hoverEnterEvent(event);
    Q_EMIT feedbackRequested(false);
}

void SelectorItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        m_frame = SelectorPresentation::frame({ 0, 0, int(width()), int(height()) });
        update();
        Q_EMIT layoutChanged();
    }
}

void SelectorItem::paint(QPainter* painter) {
    const int count = m_inputActive ? m_inputCount : m_count;
    if (m_frame.bounds.isEmpty() || count <= 0) {
        return;
    }
    auto labels = SelectorPresentation::labels(m_frame.bounds, previewIndex(), count, 0);
    const auto current = NativeControlText::layout(QString::fromUtf8(labels.current.toRawUTF8()),
            labels.currentHeight, NativeControlText::Face::DefaultSans);
    const auto total = NativeControlText::layout(QString::fromUtf8(labels.total.toRawUTF8()), labels.totalHeight);
    labels = SelectorPresentation::labels(m_frame.bounds, previewIndex(), count, int(current.metrics.advance));
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->setRenderHint(QPainter::TextAntialiasing);
    NativeControlText::draw(*painter, current, QPointF(labels.currentBaseline.x, labels.currentBaseline.y),
            QColor::fromRgba(labels.currentInk.getARGB()));
    NativeControlText::draw(*painter, total, QPointF(labels.totalBaseline.x, labels.totalBaseline.y),
            QColor::fromRgba(labels.totalInk.getARGB()));
    painter->setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter->drawImage(nativeRect(m_frame.topArrow), m_arrows, nativeRect(SelectorPresentation::topArrowSource()));
    painter->drawImage(nativeRect(m_frame.bottomArrow), m_arrows, nativeRect(SelectorPresentation::bottomArrowSource()));
    painter->restore();
}

}
