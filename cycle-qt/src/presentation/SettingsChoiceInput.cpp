#include <QCursor>
#include <QMouseEvent>
#include <QQuickWindow>

#include "SettingsChoiceInput.h"

namespace CycleQt {

SettingsChoiceInput::SettingsChoiceInput(QObject* parent) : QObject(parent) {}

SettingsChoiceInput::~SettingsChoiceInput() {
    observeWindow(nullptr);
}

void SettingsChoiceInput::setTarget(QQuickItem* target) {
    if (m_target == target) {
        return;
    }
    disconnect(m_windowChanged);
    disconnect(m_targetDestroyed);
    m_target = target;
    if (m_target != nullptr) {
        m_windowChanged = connect(m_target, &QQuickItem::windowChanged, this, [this](QQuickWindow* window) {
            observeWindow(window);
            setHoverAllowed(true);
        });
        m_targetDestroyed = connect(m_target, &QObject::destroyed, this, [this] {
            observeWindow(nullptr);
            const QPointer<SettingsChoiceInput> alive(this);
            setHoverAllowed(true);
            if (alive != nullptr) {
                Q_EMIT targetChanged();
            }
        });
    }
    observeWindow(target != nullptr ? target->window() : nullptr);
    const QPointer<SettingsChoiceInput> alive(this);
    setHoverAllowed(true);
    if (alive != nullptr) {
        Q_EMIT targetChanged();
    }
}

void SettingsChoiceInput::beginKeyboardNavigation() {
    if (m_target == nullptr || m_window == nullptr || !m_target->hasActiveFocus()
            || !m_target->isEnabled() || !m_target->isVisible()) {
        return;
    }
    m_pointerAnchor = QCursor::pos();
    setHoverAllowed(false);
}

void SettingsChoiceInput::observeWindow(QQuickWindow* window) {
    if (m_window == window) {
        return;
    }
    if (m_window != nullptr) {
        m_window->removeEventFilter(this);
    }
    m_window = window;
    if (m_window != nullptr) {
        m_window->installEventFilter(this);
    }
}

void SettingsChoiceInput::setHoverAllowed(bool allowed) {
    if (m_hoverAllowed == allowed) {
        return;
    }
    m_hoverAllowed = allowed;
    Q_EMIT hoverAllowedChanged();
}

bool SettingsChoiceInput::eventFilter(QObject* watched, QEvent* event) {
    if (watched != m_window || event->type() != QEvent::MouseMove || m_hoverAllowed) {
        return false;
    }
    const auto* movement = dynamic_cast<QMouseEvent*>(event);
    if (movement == nullptr || movement->source() != Qt::MouseEventNotSynthesized
            || movement->globalPosition().toPoint() == m_pointerAnchor
            || QCursor::pos() == m_pointerAnchor) {
        return false;
    }
    // Run before Quick routes this same movement to the popup delegates.
    // Notification may destroy the receiver; Qt must not continue into it.
    const QPointer<QObject> receiver(watched);
    setHoverAllowed(true);
    return receiver == nullptr;
}

}
