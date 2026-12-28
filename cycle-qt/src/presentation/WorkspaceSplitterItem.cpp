#include <limits>

#include <QCursor>
#include <QEvent>
#include <QHoverEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QQuickWindow>
#include <QtMath>

#include "WorkspaceSplitterItem.h"

namespace CycleQt {
namespace {

QRect nativeRect(const juce::Rectangle<int>& bounds) {
    return { bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight() };
}

}

WorkspaceSplitterItem::WorkspaceSplitterItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::LeftButton);
    setAcceptHoverEvents(true);
    setAcceptTouchEvents(false);
    setActiveFocusOnTab(false);
    setClip(true);
    setCursor(QCursor(Qt::SizeVerCursor));
    connect(this, &QQuickItem::windowChanged, this, &WorkspaceSplitterItem::observeWindow);
    const auto cancelIfInactive = [this] {
        if (!isVisible() || !isEnabled()) {
            finishDrag(true);
        }
    };
    connect(this, &QQuickItem::visibleChanged, this, cancelIfInactive);
    connect(this, &QQuickItem::enabledChanged, this, cancelIfInactive);
    observeWindow(window());
}

WorkspaceSplitterItem::~WorkspaceSplitterItem() {
    if (m_model != nullptr) {
        disconnect(m_model, nullptr, this, nullptr);
    }
    finishDrag(true);
}

void WorkspaceSplitterItem::setModel(CycleLayoutItem* model) {
    if (m_model == model) {
        return;
    }
    Q_ASSERT(model == nullptr || model->thread() == thread());
    const QPointer<WorkspaceSplitterItem> alive(this);
    const QPointer<CycleLayoutItem> next(model);
    if (m_model != nullptr) {
        disconnect(m_model, nullptr, this, nullptr);
    }
    m_model = next;
    finishDrag(true);
    if (!alive || m_model != next) {
        return;
    }
    if (m_model != nullptr) {
        connect(m_model, &CycleLayoutItem::regionsChanged, this, &WorkspaceSplitterItem::synchronizeModel);
        connect(m_model, &CycleLayoutItem::splitterGestureChanged, this, &WorkspaceSplitterItem::synchronizeModel);
        connect(m_model, &QObject::destroyed, this, &WorkspaceSplitterItem::synchronizeModel);
        connect(m_model, &QObject::destroyed, this, &WorkspaceSplitterItem::modelChanged);
    }
    synchronizeModel();
    if (alive && m_model == next) {
        Q_EMIT modelChanged();
    }
}

void WorkspaceSplitterItem::setSplitterId(int id) {
    if (m_splitterId == id) {
        return;
    }
    const QPointer<WorkspaceSplitterItem> alive(this);
    m_splitterId = id;
    finishDrag(true);
    if (!alive || m_splitterId != id) {
        return;
    }
    synchronizeModel();
    if (alive && m_splitterId == id) {
        Q_EMIT splitterIdChanged();
    }
}

void WorkspaceSplitterItem::synchronizeModel() {
    const bool sideBySide = m_model != nullptr && m_model->splitterSideBySide(m_splitterId);
    if (m_sideBySide != sideBySide) {
        m_sideBySide = sideBySide;
        setCursor(QCursor(sideBySide ? Qt::SizeHorCursor : Qt::SizeVerCursor));
        refreshFrame();
    }
    const bool absent = m_model == nullptr || m_model->splitterBounds(m_splitterId).isEmpty();
    if (m_dragging && (absent || m_model != m_dragModel
            || (!m_acquiring && !ownsGesture(m_dragModel, m_token)))) {
        finishDrag(true);
    }
}

void WorkspaceSplitterItem::geometryChange(const QRectF& next, const QRectF& previous) {
    const QPointer<WorkspaceSplitterItem> alive(this);
    QQuickPaintedItem::geometryChange(next, previous);
    if (!alive) {
        return;
    }
    if (next.size() != previous.size()) {
        refreshFrame();
    }
    if (next.isEmpty()) {
        finishDrag(true);
    }
}

void WorkspaceSplitterItem::refreshFrame() {
    m_frame.reset();
    constexpr int largest = std::numeric_limits<int>::max();
    if (width() >= 1 && height() >= 1 && width() < largest && height() < largest) {
        m_frame = std::make_shared<const DraggerPresentation::Frame>(
                DraggerPresentation::frame(int(width()), int(height()), m_sideBySide));
    }
    update();
}

void WorkspaceSplitterItem::paint(QPainter* painter) {
    const auto frame = m_frame;
    if (frame == nullptr) {
        return;
    }
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->setRenderHint(QPainter::Antialiasing, false);
    if (!frame->fill.bounds.isEmpty()) {
        painter->fillRect(nativeRect(frame->fill.bounds), QColor::fromRgba(frame->fill.colour.getARGB()));
    }
    painter->fillRect(nativeRect(frame->gripRect), QColor::fromRgba(frame->gripColour.getARGB()));
    for (const auto& stipple : frame->stippleRects) {
        painter->fillRect(nativeRect(stipple.bounds), QColor::fromRgba(stipple.colour.getARGB()));
    }
    painter->restore();
}

void WorkspaceSplitterItem::hoverEnterEvent(QHoverEvent* event) {
    event->accept();
    Q_EMIT feedback(QString());
}

void WorkspaceSplitterItem::mousePressEvent(QMouseEvent* event) {
    event->ignore();
    const QPointer<CycleLayoutItem> source = m_model;
    if (event->button() != Qt::LeftButton || m_dragging || m_acquiring
            || source == nullptr || source->splitterGestureId() != 0
            || !isEnabled() || !isVisible() || width() <= 0 || height() <= 0
            || source->splitterBounds(m_splitterId).isEmpty()) {
        return;
    }
    const QPointer<WorkspaceSplitterItem> alive(this);
    m_pressGlobal = event->globalPosition();
    m_dragModel = source;
    m_dragging = true;
    m_acquiring = true;
    setKeepMouseGrab(true);
    const auto token = source->beginSplitterDrag(m_splitterId);
    if (alive && m_dragging && m_dragModel == source) {
        m_token = token;
        m_acquiring = false;
        synchronizeModel();
        if (alive && m_dragging) {
            event->accept();
        }
        return;
    }
    if (alive) {
        m_acquiring = false;
    }
    finishGesture(source, token, true);
}

void WorkspaceSplitterItem::mouseMoveEvent(QMouseEvent* event) {
    if (m_acquiring || !m_dragging || !ownsGesture(m_dragModel, m_token)
            || !event->buttons().testFlag(Qt::LeftButton)) {
        event->ignore();
        finishDrag(true);
        return;
    }
    event->accept();
    const QPointF delta = event->globalPosition() - m_pressGlobal;
    const QPointer<CycleLayoutItem> source = m_dragModel;
    const auto token = m_token;
    // Publication can delete this grip or replace the gesture; keep the issued token local.
    source->updateSplitterDrag(token, qRound(m_sideBySide ? delta.x() : delta.y()));
}

void WorkspaceSplitterItem::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton || !m_dragging) {
        event->ignore();
        return;
    }
    event->accept();
    finishDrag(false);
}

void WorkspaceSplitterItem::finishDrag(bool cancelled) {
    if (!m_dragging) {
        return;
    }
    const QPointer<CycleLayoutItem> source = m_dragModel;
    const auto token = m_token;
    m_dragging = false;
    m_token = 0;
    m_dragModel = nullptr;
    setKeepMouseGrab(false);
    ungrabMouse();
    finishGesture(source, token, cancelled);
}

void WorkspaceSplitterItem::finishGesture(QPointer<CycleLayoutItem> source, qulonglong token, bool cancelled) {
    if (!ownsGesture(source, token)) {
        return;
    }
    if (cancelled) {
        source->cancelSplitterDrag(token);
    } else {
        source->endSplitterDrag(token);
    }
}

void WorkspaceSplitterItem::observeWindow(QQuickWindow* window) {
    if (m_window != nullptr) {
        m_window->removeEventFilter(this);
    }
    m_window = window;
    if (m_window != nullptr) {
        m_window->installEventFilter(this);
    }
    finishDrag(true);
}

bool WorkspaceSplitterItem::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_window && (event->type() == QEvent::WindowDeactivate || event->type() == QEvent::Hide)) {
        finishDrag(true);
    }
    return false;
}

}
