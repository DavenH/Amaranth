#include <cmath>
#include <limits>

#include <QHoverEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QQuickWindow>
#include <QWheelEvent>

#include <UI/Presentation/MidiKeyboardPresentation.h>

#include "KeyboardItem.h"

namespace CycleQt {
namespace {

QRect nativeRect(juce::Rectangle<int> rect) {
    return { rect.getX(), rect.getY(), rect.getWidth(), rect.getHeight() };
}

int pixelExtent(qreal size) {
    if (!std::isfinite(size) || size <= 0) {
        return 0;
    }
    return int(qMin(size, qreal(std::numeric_limits<int>::max())));
}

void drawKey(QPainter& painter, const QImage& keys, const KeyboardSnapshot& snapshot, int note, bool black) {
    if (note >= 128) {
        return;
    }
    const auto noteIndex = size_t(note);
    const auto layers = MidiKeyboardPresentation::keyLayers(snapshot.frame->keys[noteIndex], black,
            snapshot.down[noteIndex], snapshot.hover[noteIndex], snapshot.audition == note, false, keys.height());
    for (int layerIndex = 0; layerIndex < layers.count; ++layerIndex) {
        const auto& layer = layers.items[size_t(layerIndex)];
        painter.setOpacity(layer.opacity);
        painter.drawImage(nativeRect(layer.destination), keys, nativeRect(layer.source));
    }
}

}

KeyboardItem::KeyboardItem(QQuickItem* parent) :
        QQuickPaintedItem (parent)
    ,   m_keys            (QStringLiteral(":/cycle-native/resources/cycle-v1/keys2.png")) {
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
    setAcceptHoverEvents(true);
    setClip(true);
    connect(this, &QQuickItem::windowChanged, this, &KeyboardItem::observeWindow);
    connect(this, &QQuickItem::visibleChanged, this, [this] {
        if (!isVisible()) {
            cancelPointers();
        }
    });
    connect(this, &QQuickItem::enabledChanged, this, [this] {
        if (!isEnabled()) {
            cancelPointers();
        }
    });
    observeWindow(window());
}

KeyboardItem::~KeyboardItem() {
    if (m_model != nullptr) {
        disconnect(m_model, nullptr, this, nullptr);
        m_model->cancelPointers();
    }
}

void KeyboardItem::setModel(KeyboardPanelModel* model) {
    if (m_model == model) {
        return;
    }
    const QPointer<KeyboardItem> alive(this);
    const QPointer<KeyboardPanelModel> previous = m_model;
    if (previous != nullptr) {
        disconnect(previous, nullptr, this, nullptr);
    }
    m_model = model;
    if (m_model != nullptr) {
        connect(m_model, &KeyboardPanelModel::presentationChanged, this, &KeyboardItem::synchronizeSnapshot);
        connect(m_model, &QObject::destroyed, this, [this] {
            m_model = nullptr;
            synchronizeSnapshot();
            Q_EMIT modelChanged();
        });
    }
    synchronizeSnapshot();
    if (previous != nullptr) {
        previous->cancelPointers();
    }
    if (alive) {
        resizeModel();
    }
    if (alive) {
        Q_EMIT modelChanged();
    }
}

void KeyboardItem::synchronizeSnapshot() {
    m_snapshot = m_model != nullptr ? m_model->snapshot() : nullptr;
    update();
}

void KeyboardItem::resizeModel() {
    if (m_model != nullptr) {
        m_model->resize(pixelExtent(width()), pixelExtent(height()));
    }
}

void KeyboardItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickPaintedItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        resizeModel();
    }
}

void KeyboardItem::paint(QPainter* painter) {
    // QQuickPaintedItem synchronizes with the GUI thread; paint only consumes the held render product.
    const auto snapshot = m_snapshot;
    painter->save();
    painter->setClipRect(boundingRect(), Qt::IntersectClip);
    painter->fillRect(boundingRect(), Qt::white);
    if (snapshot != nullptr && snapshot->frame != nullptr && !m_keys.isNull()) {
        painter->setRenderHint(QPainter::SmoothPixmapTransform, false);
        for (int octave = 0; octave < 128; octave += 12) {
            for (const int pitchClass : { 0, 2, 4, 5, 7, 9, 11 }) {
                drawKey(*painter, m_keys, *snapshot, octave + pitchClass, false);
            }
            for (const int pitchClass : { 1, 3, 6, 8, 10 }) {
                drawKey(*painter, m_keys, *snapshot, octave + pitchClass, true);
            }
        }
    }
    painter->restore();
}

void KeyboardItem::forward(CycleKeyboardInput::Phase phase, QPointF position, bool rightButton) {
    if (m_model != nullptr) {
        m_model->pointer(phase, { { float(position.x()), float(position.y()) }, 0, rightButton });
    }
}

void KeyboardItem::hoverEnterEvent(QHoverEvent* event) {
    event->accept();
    forward(CycleKeyboardInput::Phase::Enter, event->position());
}

void KeyboardItem::hoverMoveEvent(QHoverEvent* event) {
    event->accept();
    forward(CycleKeyboardInput::Phase::Move, event->position());
}

void KeyboardItem::hoverLeaveEvent(QHoverEvent* event) {
    event->accept();
    forward(CycleKeyboardInput::Phase::Leave, event->position());
}

void KeyboardItem::mousePressEvent(QMouseEvent* event) {
    event->accept();
    forward(CycleKeyboardInput::Phase::Down, event->position(), event->button() == Qt::RightButton);
}

void KeyboardItem::mouseDoubleClickEvent(QMouseEvent* event) {
    mousePressEvent(event);
}

void KeyboardItem::mouseMoveEvent(QMouseEvent* event) {
    event->accept();
    forward(CycleKeyboardInput::Phase::Drag, event->position(), event->buttons().testFlag(Qt::RightButton));
}

void KeyboardItem::mouseReleaseEvent(QMouseEvent* event) {
    event->accept();
    forward(CycleKeyboardInput::Phase::Up, event->position(), event->button() == Qt::RightButton);
}

void KeyboardItem::mouseUngrabEvent() {
    cancelPointers();
}

void KeyboardItem::wheelEvent(QWheelEvent* event) {
    event->accept();
    // JUCE's X11 wheel notch is 50/256; Qt reports 120 angle units per notch.
    // Precise pixel deltas use JUCE's macOS scrollingDelta scale, 0.5/256 per pixel.
    const bool precise = !event->pixelDelta().isNull();
    const auto delta = precise ? event->pixelDelta() : event->angleDelta();
    const float scale = precise ? 0.5f / 256.0f : 50.0f / (256.0f * 120.0f);
    if (m_model != nullptr) {
        m_model->wheel(float(delta.x()) * scale, float(delta.y()) * scale);
    }
}

void KeyboardItem::cancelPointers() {
    if (m_model != nullptr) {
        m_model->cancelPointers();
    }
}

void KeyboardItem::observeWindow(QQuickWindow* window) {
    if (m_window == window) {
        return;
    }
    disconnect(m_windowActive);
    disconnect(m_windowVisible);
    m_window = window;
    if (window != nullptr) {
        m_windowActive = connect(window, &QWindow::activeChanged, this, [this] {
            if (m_window != nullptr && !m_window->isActive()) {
                cancelPointers();
            }
        });
        m_windowVisible = connect(window, &QWindow::visibleChanged, this, [this](bool visible) {
            if (!visible) {
                cancelPointers();
            }
        });
    }
    cancelPointers();
}

}
