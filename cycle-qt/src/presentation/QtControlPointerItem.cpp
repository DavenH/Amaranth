#include <cmath>
#include <limits>
#include <utility>

#include <QCursor>
#include <QHoverEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QQuickWindow>

#include <UI/Presentation/HSliderPresentation.h>
#include <UI/Presentation/KnobPresentation.h>

#include "QtControlPointerItem.h"
#include "QtControlCursorProvider.h"
#include "QtInputModifiers.h"

namespace CycleQt {
namespace {

using Drag = juce::SliderDragState;

Drag::Facts dragFacts(const QtControlPointerItem& item) {
    Drag::Facts facts;
    const bool rotary = item.style() == QtControlPointerItem::Style::RotaryVertical;
    const bool horizontal = item.style() == QtControlPointerItem::Style::LinearHorizontal;
    facts.direction = horizontal ? Drag::Direction::horizontal : Drag::Direction::vertical;
    facts.relative = rotary;
    facts.invertedLinearPosition = !horizontal;
    facts.modifierToSwapModes = juce::ModifierKeys::ctrlAltCommandModifiers;
    facts.rangeStart = item.minimum();
    facts.rangeEnd = item.maximum();
    facts.interval = item.interval();
    if (rotary) {
        facts.fullDragExtent = KnobPresentation::dragSensitivity;
    } else {
        facts.regionStart = HSliderPresentation::inputInset(int(item.width()), int(item.height()));
        facts.regionSize = int(horizontal ? item.width() : item.height()) - 2 * facts.regionStart;
    }
    return facts;
}

juce::Point<float> inputPosition(QtControlPointerItem::Style style, bool mirrored,
                                 float width, juce::Point<float> point) {
    if (style == QtControlPointerItem::Style::LinearHorizontal && mirrored) {
        point.x = width - point.x;
    }
    return point;
}

}

struct QtControlPointerItem::Capture {
    Capture(QtControlPointerItem& item, const QMouseEvent& event, qulonglong serial) :
            serial (serial)
        ,   button (event.button())
        ,   cursor (item, event.globalPosition()) {
    }

    void initialize(const QtControlPointerItem& item, const QPointF& deliveredPosition) {
        style = item.style();
        mirrored = item.mirrored();
        width = float(item.width());
        height = float(item.height());
        range = juce::NormalisableRange<double>(item.minimum(), item.maximum(), item.interval());
        facts = dragFacts(item);
        const juce::Point<float> local { float(deliveredPosition.x()), float(deliveredPosition.y()) };
        numeric.mouseDownPosition = numeric.lastPosition = inputPosition(style, mirrored, width, local);
        numeric.desiredValue = numeric.valueOnMouseDown = item.value();
    }

    struct Callbacks final : Drag::Callbacks {
        explicit Callbacks(Capture& capture) : capture(capture) {}

        double valueToProportion(double value) override { return capture.range.convertTo0to1(value); }
        double proportionToValue(double value) override { return capture.range.convertFrom0to1(value); }
        void enableUnbounded() override { effectsAvailable = capture.cursor.enableUnbounded(); }

        Capture& capture;
        bool effectsAvailable { true };
    };

    qulonglong serial {};
    Qt::MouseButton button { Qt::NoButton };
    Style style { Style::RotaryVertical };
    bool mirrored {};
    float width {};
    float height {};
    bool accepting {};
    bool admitted {};
    juce::NormalisableRange<double> range;
    Drag::Facts facts;
    Drag numeric;
    QtControlCursorProvider cursor;
};

QtControlPointerItem::QtControlPointerItem(QQuickItem* parent) : QQuickItem(parent) {
    setAcceptedMouseButtons(Qt::LeftButton);
    setAcceptTouchEvents(false);
    setAcceptHoverEvents(true);
    setActiveFocusOnTab(false);
    updateCursor();
    connect(this, &QQuickItem::windowChanged, this, &QtControlPointerItem::observeWindow);
    const auto checkVisibility = [this] {
        if (!isVisible() || !isEnabled()) {
            finishCapture(true);
        }
    };
    connect(this, &QQuickItem::visibleChanged, this, checkVisibility);
    connect(this, &QQuickItem::enabledChanged, this, checkVisibility);
    observeWindow(window());
}

QtControlPointerItem::~QtControlPointerItem() {
    m_destroying = true;
    finishCapture(true);
}

bool QtControlPointerItem::pressed() const { return m_capture && m_capture->admitted; }
qulonglong QtControlPointerItem::captureSerial() const { return m_capture ? m_capture->serial : 0; }

void QtControlPointerItem::setFocusTarget(QQuickItem* target) {
    if (m_focusTarget == target) {
        return;
    }
    for (const auto& connection : m_focusConnections) {
        disconnect(connection);
    }
    m_focusConnections.clear();
    m_focusTarget = target;
    if (target) {
        const auto checkFocus = [this] {
            if (!m_focusTarget || !m_focusTarget->hasActiveFocus()
                    || !m_focusTarget->isEnabled() || !m_focusTarget->isVisible()) {
                finishCapture(true);
            }
        };
        m_focusConnections.push_back(connect(target, &QQuickItem::activeFocusChanged, this, checkFocus));
        m_focusConnections.push_back(connect(target, &QQuickItem::enabledChanged, this, checkFocus));
        m_focusConnections.push_back(connect(target, &QQuickItem::visibleChanged, this, checkFocus));
        m_focusConnections.push_back(connect(target, &QObject::destroyed, this, [this] { finishCapture(true); }));
    }
    const QPointer<QtControlPointerItem> alive(this);
    finishCapture(true);
    if (alive && m_focusTarget == target) {
        Q_EMIT focusTargetChanged();
    }
}

void QtControlPointerItem::setValue(double value) {
    if (std::isfinite(value) && value != m_value) {
        m_value = value;
        Q_EMIT valueChanged();
    }
}

void QtControlPointerItem::setRangeFact(double& fact, double value) {
    if (std::isfinite(value) && fact != value) {
        fact = value;
        configurationUpdated();
    }
}

void QtControlPointerItem::setMinimum(double minimum) { setRangeFact(m_minimum, minimum); }
void QtControlPointerItem::setMaximum(double maximum) { setRangeFact(m_maximum, maximum); }

void QtControlPointerItem::setInterval(double interval) {
    if (interval >= 0) {
        setRangeFact(m_interval, interval);
    }
}

void QtControlPointerItem::setStyle(Style style) {
    if (style < Style::LinearHorizontal || style > Style::RotaryVertical || m_style == style) {
        return;
    }
    m_style = style;
    configurationUpdated();
}

void QtControlPointerItem::setMirrored(bool mirrored) {
    if (m_mirrored != mirrored) {
        m_mirrored = mirrored;
        configurationUpdated();
    }
}

void QtControlPointerItem::setOrdinaryButtons(int buttons) {
    const auto next = Qt::MouseButtons::fromInt(buttons);
    if (acceptedMouseButtons() != next) {
        const QPointer<QtControlPointerItem> alive(this);
        setAcceptedMouseButtons(next);
        if (alive) {
            configurationUpdated();
        }
    }
}

void QtControlPointerItem::setBlockedMovementButtons(int buttons) {
    const auto next = Qt::MouseButtons::fromInt(buttons);
    if (m_blockedMovementButtons != next) {
        m_blockedMovementButtons = next;
        configurationUpdated();
    }
}

void QtControlPointerItem::configurationUpdated() {
    const QPointer<QtControlPointerItem> alive(this);
    finishCapture(true);
    if (alive) {
        updateCursor();
        Q_EMIT configurationChanged();
    }
}

void QtControlPointerItem::updateCursor() {
    setCursor(QCursor(m_style == Style::LinearHorizontal ? Qt::SizeHorCursor : Qt::SizeVerCursor));
}

bool QtControlPointerItem::inputReady() const {
    if (m_destroying || !isEnabled() || !isVisible() || !m_window || !m_window->isActive()
            || !m_focusTarget || !m_focusTarget->isEnabled() || !m_focusTarget->isVisible()
            || m_maximum <= m_minimum) {
        return false;
    }
    return geometryReady();
}

bool QtControlPointerItem::geometryReady() const {
    constexpr int largest = std::numeric_limits<int>::max();
    if (!std::isfinite(width()) || !std::isfinite(height())
            || width() < 1 || height() < 1 || width() >= largest || height() >= largest) {
        return false;
    }
    return dragFacts(*this).regionSize > 0;
}

bool QtControlPointerItem::current(const Held& capture) const {
    return capture && capture == m_capture && !m_destroying;
}

bool QtControlPointerItem::admit(qulonglong serial) {
    const auto capture = m_capture;
    if (!capture || capture->serial != serial || !capture->accepting || !inputReady()
            || !m_focusTarget->hasActiveFocus()) {
        return false;
    }
    if (!capture->admitted) {
        capture->admitted = true;
        const QPointer<QtControlPointerItem> alive(this);
        setKeepMouseGrab(true);
        grabMouse();
        if (!alive || !current(capture)) {
            return false;
        }
        Q_EMIT pressedChanged();
        return alive && current(capture) && capture->admitted;
    }
    return true;
}

void QtControlPointerItem::cancelInput(qulonglong serial) {
    if (m_capture && m_capture->serial == serial) {
        finishCapture(true);
    }
}

void QtControlPointerItem::mousePressEvent(QMouseEvent* event) {
    if (!acceptedMouseButtons().testFlag(event->button())) {
        event->ignore();
        return;
    }
    event->accept();
    const auto deliveredPosition = event->position();
    const QPointer<QtControlPointerItem> alive(this);
    const auto previousSerial = m_nextSerial;
    finishCapture(true);
    if (!alive || m_nextSerial != previousSerial || !inputReady()) {
        return;
    }
    const auto capture = std::make_shared<Capture>(*this, *event, ++m_nextSerial);
    m_capture = capture;
    m_window->installEventFilter(this);
    Q_EMIT captureSerialChanged();
    if (!alive || !current(capture)) {
        return;
    }
    m_focusTarget->forceActiveFocus(Qt::MouseFocusReason);
    if (!alive || !current(capture)) {
        return;
    }
    if (!inputReady()) {
        finishCapture(true);
        return;
    }
    capture->initialize(*this, deliveredPosition);
    const auto initialPosition = capture->numeric.mouseDownPosition;
    capture->accepting = true;
    Q_EMIT pressRequested(capture->serial);
    capture->accepting = false;
    if (!alive || !current(capture)) {
        return;
    }
    if (!capture->admitted) {
        finishCapture(true);
        return;
    }
    updatePointer(capture, QPointF(initialPosition.x, initialPosition.y), event->modifiers(), false);
}

void QtControlPointerItem::mouseMoveEvent(QMouseEvent* event) {
    event->accept();
    const auto capture = m_capture;
    if (!capture || !capture->admitted) {
        return;
    }
    if (!event->buttons().testFlag(capture->button) || !inputReady()) {
        finishCapture(true);
        return;
    }
    capture->cursor.observe(event->globalPosition());
    if (event->buttons() & m_blockedMovementButtons) {
        completeMovement(capture, true);
        return;
    }
    const auto local = capture->cursor.localPosition(event->position());
    const auto position = inputPosition(capture->style, capture->mirrored, float(width()), local);
    updatePointer(capture, QPointF(position.x, position.y), event->modifiers(), true);
}

void QtControlPointerItem::updatePointer(const Held& capture, QPointF deliveredPosition,
                                       Qt::KeyboardModifiers modifiers, bool movement) {
    if (!current(capture) || !capture->admitted) {
        return;
    }
    const QPointer<QtControlPointerItem> alive(this);
    const juce::Point<float> position { float(deliveredPosition.x()), float(deliveredPosition.y()) };
    if (movement) {
        Q_EMIT aboutToUpdate(capture->serial);
    }
    if (!alive || !current(capture) || !capture->admitted) {
        return;
    }
    capture->facts = dragFacts(*this);
    capture->width = float(width());
    capture->height = float(height());
    Capture::Callbacks callbacks(*capture);
    capture->numeric.advance(position, qtInputModifiers(modifiers).getRawFlags(), capture->facts, callbacks);
    if (!alive || !current(capture)) {
        return;
    }
    if (!callbacks.effectsAvailable) {
        finishCapture(true);
        return;
    }
    capture->numeric.constrainDesired(m_minimum, m_maximum);
    const auto requested = capture->range.snapToLegalValue(capture->numeric.desiredValue);
    if (!juce::approximatelyEqual(requested, m_value)) {
        Q_EMIT valueRequested(capture->serial, requested);
    }
    if (!alive || !current(capture)) {
        return;
    }
    capture->numeric.commitPointer(position);
    completeMovement(capture, movement);
}

void QtControlPointerItem::completeMovement(const Held& capture, bool report) {
    const QPointer<QtControlPointerItem> alive(this);
    if (report) {
        Q_EMIT updated(capture->serial);
    }
    if (!alive || !current(capture)) {
        return;
    }
    const bool applied = capture->cursor.afterDrag();
    if (alive && current(capture) && !applied) {
        finishCapture(true);
    }
}

void QtControlPointerItem::restorePointer(const Held& capture) const {
    if (!capture->cursor.unbounded()) {
        return;
    }
    const auto acceptedValue = m_value;
    const bool currentLinear = capture->style != Style::RotaryVertical
            && capture->style == m_style && capture->mirrored == m_mirrored
            && capture->range.start == m_minimum && capture->range.end == m_maximum
            && capture->range.interval == m_interval && geometryReady();
    const auto facts = currentLinear ? dragFacts(*this) : capture->facts;
    const auto currentWidth = currentLinear ? float(width()) : capture->width;
    const auto currentHeight = currentLinear ? float(height()) : capture->height;
    capture->cursor.disableUnbounded();
    if (!capture->cursor.ownerCurrent()) {
        return;
    }
    Capture::Callbacks callbacks(*capture);
    juce::Point<float> global;
    if (capture->style == Style::RotaryVertical) {
        global = capture->numeric.rotaryRestoreTarget(acceptedValue, facts.fullDragExtent, facts.direction,
                capture->cursor.mouseDownGlobal(), capture->cursor.ownerBounds(), callbacks);
        capture->numeric.rebaseAfterRotaryRestore(capture->cursor.toLocal(global));
    } else {
        const auto pixel = Drag::linearSliderPosition(acceptedValue, facts, callbacks);
        const auto local = inputPosition(capture->style, capture->mirrored, currentWidth,
                { capture->style == Style::LinearHorizontal ? pixel : currentWidth / 2.0f,
                  capture->style == Style::LinearVertical ? pixel : currentHeight / 2.0f });
        global = capture->cursor.toGlobal(local);
    }
    capture->cursor.warp(global);
}

void QtControlPointerItem::finishCapture(bool cancelled) {
    const auto capture = std::exchange(m_capture, Held {});
    if (!capture) {
        return;
    }
    const QPointer<QtControlPointerItem> alive(this);
    if (m_window) {
        m_window->removeEventFilter(this);
    }
    restorePointer(capture);
    if (!alive) {
        return;
    }
    setKeepMouseGrab(false);
    ungrabMouse();
    if (!alive) {
        return;
    }
    Q_EMIT finished(capture->serial, cancelled);
    if (alive && !m_capture) {
        Q_EMIT captureSerialChanged();
        if (alive && !m_capture && capture->admitted) {
            Q_EMIT pressedChanged();
        }
    }
}

void QtControlPointerItem::mouseReleaseEvent(QMouseEvent* event) {
    event->accept();
    if (m_capture && event->button() == m_capture->button) {
        finishCapture(false);
    }
}

void QtControlPointerItem::mouseDoubleClickEvent(QMouseEvent* event) { mousePressEvent(event); }
void QtControlPointerItem::mouseUngrabEvent() { finishCapture(true); }

void QtControlPointerItem::geometryChange(const QRectF& next, const QRectF& previous) {
    const QPointer<QtControlPointerItem> alive(this);
    QQuickItem::geometryChange(next, previous);
    if (alive && (next.width() < 1 || next.height() < 1)) {
        finishCapture(true);
    }
}

void QtControlPointerItem::hoverEnterEvent(QHoverEvent* event) {
    event->accept();
    Q_EMIT hoverEntered();
}

void QtControlPointerItem::hoverLeaveEvent(QHoverEvent* event) {
    event->accept();
    Q_EMIT hoverLeft();
}

void QtControlPointerItem::observeWindow(QQuickWindow* window) {
    const QPointer<QtControlPointerItem> alive(this);
    const QPointer<QQuickWindow> next(window);
    finishCapture(true);
    if (!alive || this->window() != next) {
        return;
    }
    if (m_window) {
        m_window->removeEventFilter(this);
    }
    m_window = next;
}

void QtControlPointerItem::modifierKeysChanged(Qt::KeyboardModifiers modifiers) {
    const auto capture = m_capture;
    if (capture && capture->admitted
            && Drag::isAbsoluteDragMode(qtInputModifiers(modifiers).getRawFlags(), dragFacts(*this))) {
        restorePointer(capture);
    }
}

bool QtControlPointerItem::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_window) {
        if (event->type() == QEvent::WindowDeactivate || event->type() == QEvent::Hide) {
            finishCapture(true);
        } else if (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease) {
            if (const auto* key = dynamic_cast<QKeyEvent*>(event)) {
                modifierKeysChanged(key->modifiers());
            }
        }
    }
    return false;
}

}
