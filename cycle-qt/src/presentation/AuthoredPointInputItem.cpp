#include <utility>

#include <QFocusEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QWheelEvent>

#include "AuthoredPointInputItem.h"
#include "PointInputAdapter.h"
#include "QtInputModifiers.h"
#include "../ViewportWheelInput.h"

namespace CycleQt {

AuthoredPointInputItem::AuthoredPointInputItem(QQuickItem* parent) : QQuickItem(parent) {
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton | Qt::MiddleButton);
    updateCursor();
    connect(this, &QQuickItem::visibleChanged, this, [this] {
        if (!isVisible()) {
            clearViewInput();
        }
    });
    connect(this, &QQuickItem::enabledChanged, this, [this] {
        if (!isEnabled()) {
            clearViewInput();
        }
    });
    const auto extentChanged = [this] {
        if (width() <= 0 || height() <= 0) {
            clearViewInput();
        }
    };
    connect(this, &QQuickItem::widthChanged, this, extentChanged);
    connect(this, &QQuickItem::heightChanged, this, extentChanged);
}

AuthoredPointInputItem::~AuthoredPointInputItem() {
    clearCapture(false);
}

AuthoredPointInputItem::CaptureStamp AuthoredPointInputItem::captureStamp() const {
    return { m_bindingSerial, m_captureSerial, m_middle.serial() };
}

bool AuthoredPointInputItem::captureUnchanged(const CaptureStamp& stamp) const {
    return stamp.binding == m_bindingSerial && stamp.capture == m_captureSerial && stamp.middle == m_middle.serial();
}

bool AuthoredPointInputItem::captureCurrent() const {
    if (m_middle.active()) {
        return m_middle.current();
    }
    return m_token == 0 || (m_captured && m_captured.input->inputCaptureCurrent(
            m_token, m_viewport ? m_viewport->source() : nullptr));
}

void AuthoredPointInputItem::bindMiddle() {
    m_middle.bind(this, m_target.object, m_target.input, m_viewport);
}

void AuthoredPointInputItem::setTarget(PointOverlaySource* source) {
    if (source == m_target.object) {
        return;
    }
    const auto binding = ++m_bindingSerial;
    const auto capture = m_captureSerial + 1;
    const QPointer<PointOverlaySource> next(source);
    const QPointer<AuthoredPointInputItem> alive(this);
    clearViewInput();
    if (!alive || binding != m_bindingSerial || capture != m_captureSerial) {
        return;
    }
    if (m_target.object) {
        disconnect(m_target.object, nullptr, this, nullptr);
    }
    m_target = { next, next ? dynamic_cast<AuthoredPointInputTarget*>(next.data()) : nullptr };
    if (m_target) {
        connect(m_target.object, &PointOverlaySource::changed, this, [this] {
            updateCursor();
            if (!captureCurrent()) {
                clearCapture();
            }
        });
        connect(m_target.object, &QObject::destroyed, this, [this] {
            const auto binding = ++m_bindingSerial;
            m_target = {};
            const QPointer<AuthoredPointInputItem> alive(this);
            clearCapture();
            if (alive && binding == m_bindingSerial) {
                bindMiddle();
                updateCursor();
                Q_EMIT modelChanged();
            }
        });
    }
    updateCursor();
    bindMiddle();
    Q_EMIT modelChanged();
}

void AuthoredPointInputItem::setViewport(WaveformViewportModel* viewport) {
    if (viewport == m_viewport) {
        return;
    }
    const auto binding = ++m_bindingSerial;
    const auto capture = m_captureSerial + 1;
    const QPointer<WaveformViewportModel> next(viewport);
    const QPointer<AuthoredPointInputItem> alive(this);
    clearViewInput();
    if (!alive || binding != m_bindingSerial || capture != m_captureSerial) {
        return;
    }
    if (m_viewport) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = next;
    if (m_viewport) {
        connect(m_viewport, &WaveformViewportModel::sourceChanged, this, [this] {
            if (!captureCurrent()) {
                clearCapture();
            }
        });
        connect(m_viewport, &QObject::destroyed, this, [this] {
            const auto binding = ++m_bindingSerial;
            m_viewport = nullptr;
            const QPointer<AuthoredPointInputItem> alive(this);
            clearViewInput();
            if (alive && binding == m_bindingSerial) {
                bindMiddle();
                Q_EMIT viewportChanged();
            }
        });
    }
    bindMiddle();
    Q_EMIT viewportChanged();
}

void AuthoredPointInputItem::updateCursor() {
    const auto cursor = m_target
            ? static_cast<SelectionCursorPresentation::Kind>(m_target.input->inputCursor(m_middle.active()))
            : SelectionCursorPresentation::Kind::Cross;
    setCursor(pointInputCursor(cursor));
}

void AuthoredPointInputItem::hoverAt(qreal x, qreal y, int modifiers) {
    if (m_target && !pressed()) {
        const auto context = pointInputContext(m_viewport, { x, y }, Qt::NoButton, Qt::KeyboardModifiers(modifiers));
        if (context) {
            m_target.input->inputHover(*context, m_viewport->source());
        }
    }
}

void AuthoredPointInputItem::leave() {
    if (m_target) {
        m_target.input->leave();
    }
}

void AuthoredPointInputItem::clearCapture(bool notify) {
    const auto serial = ++m_captureSerial;
    const bool middle = m_middle.active();
    m_middle.finish();
    const auto token = std::exchange(m_token, 0);
    const auto captured = std::exchange(m_captured, {});
    if (token == 0 && !middle) {
        return;
    }
    const QPointer<AuthoredPointInputItem> alive(this);
    if (captured && token != 0) {
        captured.input->inputFinish(token);
    }
    if (alive && serial == m_captureSerial) {
        updateCursor();
        if (notify) {
            Q_EMIT pressedChanged();
        }
    }
}

void AuthoredPointInputItem::discardCapture(const CaptureStamp& stamp) {
    if (!captureUnchanged(stamp) || m_token == 0) {
        return;
    }
    ++m_captureSerial;
    m_token = 0;
    m_captured = {};
    updateCursor();
    Q_EMIT pressedChanged();
}

void AuthoredPointInputItem::clearViewInput() {
    auto stamp = captureStamp();
    ++stamp.capture;
    ++stamp.middle;
    const QPointer<AuthoredPointInputItem> alive(this);
    clearCapture();
    if (alive && captureUnchanged(stamp)) {
        leave();
    }
}

void AuthoredPointInputItem::cancelInput() { clearCapture(); }

bool AuthoredPointInputItem::handleToolKey(QKeyEvent* event, const std::function<bool(int)>& selectTool,
                                         const std::function<int()>& currentTool) {
    if (!hasActiveFocus() || !m_target || !selectTool) {
        return false;
    }
    const auto source = m_target.object;
    const auto stamp = captureStamp();
    const QPointer<AuthoredPointInputItem> alive(this);
    const int current = currentTool ? currentTool() : -1;
    if (!alive || !captureUnchanged(stamp) || source != m_target.object) {
        return true;
    }
    const auto selected = pointInputTool(event->key(), event->modifiers(), current);
    if (!selected) {
        return false;
    }
    const bool changed = selectTool(*selected);
    event->setAccepted(changed || current == *selected);
    if (alive && changed && captureUnchanged(stamp)) {
        clearCapture();
    }
    return true;
}

bool AuthoredPointInputItem::handleEraseKey(QKeyEvent* event, const std::function<bool()>& eraseSelected) {
    if (event->key() != Qt::Key_Delete && event->key() != Qt::Key_Backspace) {
        return false;
    }
    return handleSelectionCommandKey(event, event->key(), eraseSelected);
}

bool AuthoredPointInputItem::handleConnectKey(QKeyEvent* event, const std::function<bool()>& connectSelected) {
    return handleSelectionCommandKey(event, Qt::Key_C, connectSelected);
}

bool AuthoredPointInputItem::handleExtrudeKey(QKeyEvent* event, const std::function<bool()>& extrudeSelected) {
    return handleSelectionCommandKey(event, Qt::Key_E, extrudeSelected);
}

bool AuthoredPointInputItem::handleSelectionCommandKey(QKeyEvent* event, int key,
                                                      const std::function<bool()>& command) {
    if (event->key() != key || event->modifiers() != Qt::NoModifier
            || !hasActiveFocus() || !m_target || !command) {
        return false;
    }
    const auto stamp = captureStamp();
    const QPointer<AuthoredPointInputItem> alive(this);
    const bool accepted = command();
    event->setAccepted(accepted);
    if (alive && accepted) {
        discardCapture(stamp);
    }
    return true;
}

bool AuthoredPointInputItem::pressMiddle(QMouseEvent* event, const PointInteractionContext& context,
                                        const CaptureStamp& stamp) {
    const auto serial = m_middle.serial();
    const QPointer<AuthoredPointInputItem> alive(this);
    const bool captured = m_middle.begin(this, m_target.object, m_target.input, m_viewport, context);
    if (!alive) {
        return true;
    }
    if (stamp.binding != m_bindingSerial || stamp.capture != m_captureSerial
            || !isEnabled() || !isVisible() || !hasActiveFocus()) {
        if (captured && m_middle.serial() == serial + 1) {
            m_middle.finish();
        }
        return true;
    }
    if (!captured) {
        return pressed();
    }
    ++m_captureSerial;
    m_captured = m_target;
    m_pointer = event->position();
    event->accept();
    updateCursor();
    Q_EMIT pressedChanged();
    return true;
}

void AuthoredPointInputItem::mousePressEvent(QMouseEvent* event) {
    event->ignore();
    const auto target = m_target;
    const auto view = m_viewport;
    auto stamp = captureStamp();
    ++stamp.capture;
    const QPointer<AuthoredPointInputItem> alive(this);
    clearCapture();
    if (!alive || stamp.binding != m_bindingSerial || stamp.capture != m_captureSerial) {
        return;
    }
    forceActiveFocus(Qt::MouseFocusReason);
    if (!alive || !target || stamp.binding != m_bindingSerial || stamp.capture != m_captureSerial
            || view != m_viewport || !isEnabled() || !isVisible() || !hasActiveFocus()) {
        return;
    }
    const auto context = pointInputContext(view, event->position(), event->buttons(), event->modifiers());
    if (!context) {
        return;
    }
    if (event->buttons().testFlag(Qt::MiddleButton) && pressMiddle(event, *context, stamp)) {
        return;
    }
    const auto token = target.input->inputPress(*context, view->source());
    if (!alive) {
        if (target && token != 0) {
            target.input->inputFinish(token);
        }
        return;
    }
    if (token == 0 || !target) {
        return;
    }
    if (stamp.binding != m_bindingSerial || stamp.capture != m_captureSerial || view != m_viewport
            || !target.input->inputCaptureCurrent(token, view ? view->source() : nullptr)
            || !pointInputContext(view, event->position(), event->buttons(), event->modifiers())
            || !isEnabled() || !isVisible() || !hasActiveFocus()) {
        target.input->inputFinish(token);
        return;
    }
    ++m_captureSerial;
    m_token = token;
    m_captured = target;
    m_pointer = event->position();
    event->accept();
    Q_EMIT pressedChanged();
}

void AuthoredPointInputItem::mouseMoveEvent(QMouseEvent* event) {
    const bool dragging = pressed() && event->buttons() != Qt::NoButton;
    event->setAccepted(dragging);
    if (!dragging) {
        return;
    }
    m_pointer = event->position();
    const auto context = pointInputContext(m_viewport, event->position(), event->buttons(), event->modifiers());
    const auto stamp = captureStamp();
    const QPointer<AuthoredPointInputItem> alive(this);
    const bool accepted = m_middle.active() ? context && m_middle.update(*context)
            : m_captured && m_captured.input->inputMove(context, m_token, m_viewport ? m_viewport->source() : nullptr);
    if (alive && !accepted && captureUnchanged(stamp)) {
        clearCapture();
    }
}

void AuthoredPointInputItem::releaseMiddle(QMouseEvent* event) {
    const auto target = std::exchange(m_captured, {});
    const bool current = m_middle.current();
    m_middle.finish();
    ++m_captureSerial;
    const auto stamp = captureStamp();
    m_pointer = event->position();
    event->accept();
    const QPointer<AuthoredPointInputItem> alive(this);
    if (current && target) {
        target.input->inputViewReleased();
    }
    if (alive && captureUnchanged(stamp)) {
        updateCursor();
        Q_EMIT pressedChanged();
    }
}

void AuthoredPointInputItem::mouseReleaseEvent(QMouseEvent* event) {
    if (m_middle.active()) {
        releaseMiddle(event);
        return;
    }
    const auto token = std::exchange(m_token, 0);
    const auto target = std::exchange(m_captured, {});
    ++m_captureSerial;
    const auto stamp = captureStamp();
    event->setAccepted(token != 0);
    if (token == 0) {
        return;
    }
    m_pointer = event->position();
    const auto view = m_viewport;
    const auto context = pointInputContext(view, event->position(), event->buttons(), event->modifiers());
    const QPointer<AuthoredPointInputItem> alive(this);
    if (target) {
        if (context) {
            target.input->inputRelease(*context, token, view->source());
        } else {
            target.input->inputFinish(token);
        }
    }
    if (alive && captureUnchanged(stamp)) {
        updateCursor();
        Q_EMIT pressedChanged();
    }
}

void AuthoredPointInputItem::mouseDoubleClickEvent(QMouseEvent* event) { event->ignore(); }
void AuthoredPointInputItem::mouseUngrabEvent() { clearCapture(); }

void AuthoredPointInputItem::focusOutEvent(QFocusEvent* event) {
    const QPointer<AuthoredPointInputItem> alive(this);
    QQuickItem::focusOutEvent(event);
    if (alive) {
        clearCapture();
    }
}

void AuthoredPointInputItem::wheelEvent(QWheelEvent* event) {
    const auto target = m_target;
    const auto view = m_viewport;
    const auto stamp = captureStamp();
    const auto facts = viewportWheelFacts(*event);
    const auto keys = qtInputModifiers(event->modifiers());
    const QPointer<AuthoredPointInputItem> alive(this);
    if (target && target.input->inputWheel(facts.deltaY, facts.smooth, keys.isShiftDown(), keys.isCommandDown())) {
        event->accept();
        return;
    }
    if (!alive || !captureUnchanged(stamp) || target.object != m_target.object || view != m_viewport) {
        event->accept();
        return;
    }
    if (pressed()) {
        event->accept();
    } else {
        applyViewportWheel(m_viewport, *event);
    }
}

}
