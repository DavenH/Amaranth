#include <cmath>
#include <limits>

#include <QHoverEvent>
#include <QMouseEvent>
#include <QPainter>

#include "PlaybackItem.h"

namespace CycleQt {
namespace {

template<typename T>
QRectF nativeRect(juce::Rectangle<T> rect) {
    return { qreal(rect.getX()), qreal(rect.getY()), qreal(rect.getWidth()), qreal(rect.getHeight()) };
}

int extent(qreal value) {
    return std::isfinite(value) && value > 0 && value < std::numeric_limits<int>::max() ? int(value) : 0;
}

}

PlaybackItem::PlaybackItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_eye             (QImage(QStringLiteral(":/cycle-native/resources/cycle-v1/icons.png")).copy(3 * 24, 7 * 24, 24, 24)) {
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton | Qt::MiddleButton);
    setAcceptHoverEvents(true);
    setClip(true);
    synchronize();
}

void PlaybackItem::setModel(PlaybackModel* model) {
    if (m_model == model) {
        return;
    }
    const auto binding = ++m_bindingSerial;
    const QPointer<PlaybackModel> next(model);
    const QPointer<PlaybackItem> captured(this);
    setPressed(false);
    if (!captured || binding != m_bindingSerial) {
        return;
    }
    if (m_model) {
        disconnect(m_model, nullptr, this, nullptr);
    }
    m_model = next;
    if (m_model) {
        connect(m_model, &PlaybackModel::changed, this, &PlaybackItem::synchronize);
        connect(m_model, &QObject::destroyed, this, [this] {
            m_model = nullptr;
            const QPointer<PlaybackItem> alive(this);
            synchronize();
            if (alive) {
                Q_EMIT modelChanged();
            }
        });
    }
    const QPointer<PlaybackItem> alive(this);
    synchronize();
    if (alive) {
        Q_EMIT modelChanged();
    }
}

void PlaybackItem::setViewport(WaveformViewportModel* viewport) {
    if (m_viewport == viewport) {
        return;
    }
    const auto binding = ++m_bindingSerial;
    const QPointer<WaveformViewportModel> next(viewport);
    const QPointer<PlaybackItem> captured(this);
    setPressed(false);
    if (!captured || binding != m_bindingSerial) {
        return;
    }
    if (m_viewport) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = next;
    if (m_viewport) {
        connect(m_viewport, &WaveformViewportModel::viewportChanged, this, &PlaybackItem::synchronize);
        connect(m_viewport, &QObject::destroyed, this, [this] {
            m_viewport = nullptr;
            const QPointer<PlaybackItem> alive(this);
            synchronize();
            if (alive) {
                Q_EMIT viewportChanged();
            }
        });
    }
    const QPointer<PlaybackItem> alive(this);
    synchronize();
    if (alive) {
        Q_EMIT viewportChanged();
    }
}

QRectF PlaybackItem::attackRect() const { return nativeRect(m_controls.attack); }
QRectF PlaybackItem::fullRect() const { return nativeRect(m_controls.full); }

void PlaybackItem::synchronize() {
    const QPointer<PlaybackItem> alive(this);
    if (m_pressed && !captureCurrent()) {
        setPressed(false);
        if (!alive) {
            return;
        }
    }
    const auto next = PlaybackPresentation::controls(extent(width()), extent(height()));
    const bool layout = next.attack != m_controls.attack || next.full != m_controls.full;
    m_controls = next;
    const auto view = m_viewport ? m_viewport->snapshot() : nullptr;
    const auto state = m_model ? m_model->snapshot() : nullptr;
    m_frame.reset();
    if (view && state && extent(width()) >= PlaybackPresentation::controlWidth && extent(height()) > 0) {
        m_frame = PlaybackPresentation::frame(extent(width()), extent(height()), state->progress, state->depth,
                view->bounds, view->zoom, { m_eye.width(), m_eye.height() });
    }
    update();
    if (layout) {
        Q_EMIT layoutChanged();
    }
}

void PlaybackItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        synchronize();
    }
}

void PlaybackItem::paint(QPainter* painter) {
    // Paint consumes only the retained owning numeric frame and atlas cell.
    const auto& style = PlaybackPresentation::style;
    painter->save();
    painter->fillRect(boundingRect(), QColor::fromRgbF(style.backgroundBrightness, style.backgroundBrightness,
                                                    style.backgroundBrightness));
    if (m_frame) {
        const auto& frame = *m_frame;
        painter->setClipRect(nativeRect(frame.clip), Qt::IntersectClip);
        const auto end = QColor::fromRgba(style.endArgb);
        const auto head = QColor::fromRgba(style.headArgb);
        painter->fillRect(QRect(frame.endLineX, 0, 1, frame.height), end);
        painter->setPen(Qt::NoPen);
        painter->setBrush(end);
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->drawEllipse(nativeRect(frame.endCap));
        painter->setRenderHint(QPainter::Antialiasing, false);
        painter->fillRect(QRect(frame.headLineX, 0, 1, frame.height), head);
        painter->setBrush(head);
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->drawEllipse(nativeRect(frame.headCap));
        painter->setOpacity(style.bandOpacity);
        painter->fillRect(nativeRect(frame.band), QColor::fromRgbF(style.bandBrightness, style.bandBrightness,
                                                                style.bandBrightness));
        painter->setClipRect(nativeRect(frame.bandClip), Qt::IntersectClip);
        painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter->drawImage(QPoint(frame.eye.x, frame.eye.y), m_eye);
    }
    painter->restore();
}

void PlaybackItem::setPressed(bool pressed) {
    if (m_pressed != pressed) {
        m_pressed = pressed;
        if (!pressed) {
            ++m_captureSerial;
            m_capturedModel = nullptr;
            m_captureEpoch = 0;
        }
        Q_EMIT pressedChanged();
    }
}

void PlaybackItem::hoverEnterEvent(QHoverEvent* event) {
    event->accept();
    const bool available = m_model && m_model->available();
    Q_EMIT feedback(available ? tr("Set playback position (left), Set view depth (right)")
                             : m_model ? m_model->unavailableReason() : QString(),
                   { { QStringLiteral("keys"), QString() }, { QStringLiteral("left"), available },
                     { QStringLiteral("right"), available }, { QStringLiteral("middle"), available },
                     { QStringLiteral("scroll"), false } });
}

bool PlaybackItem::captureCurrent() const {
    return m_model && m_model == m_capturedModel && m_model->available() && m_model->inputEpoch() == m_captureEpoch;
}

void PlaybackItem::forward(QMouseEvent* event) {
    if (captureCurrent()) {
        m_model->pointer(juce::roundToInt(float(event->position().x())), event->buttons());
    }
}

void PlaybackItem::mousePressEvent(QMouseEvent* event) {
    if (!m_model || !m_model->available()) {
        event->ignore();
        return;
    }
    event->accept();
    const QPointer<PlaybackItem> alive(this);
    const auto capture = ++m_captureSerial;
    m_capturedModel = m_model;
    m_captureEpoch = m_model->inputEpoch();
    setPressed(true);
    if (alive && m_pressed && capture == m_captureSerial) {
        forward(event);
    }
}

void PlaybackItem::mouseMoveEvent(QMouseEvent* event) {
    event->accept();
    if (m_pressed) {
        forward(event);
    }
}

void PlaybackItem::mouseReleaseEvent(QMouseEvent* event) {
    event->accept();
    setPressed(false);
}

void PlaybackItem::mouseUngrabEvent() { setPressed(false); }

}
