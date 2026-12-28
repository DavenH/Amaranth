#pragma once

#include <memory>
#include <optional>

#include <QImage>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QVariantMap>

#include <UI/Presentation/PlaybackPresentation.h>

#include "../PlaybackModel.h"
#include "../WaveformViewportModel.h"

namespace CycleQt {

// Owns paint-ready numeric frames and translates native strip pointer events.
class PlaybackItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::PlaybackModel* model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(QRectF attackRect READ attackRect NOTIFY layoutChanged)
    Q_PROPERTY(QRectF fullRect READ fullRect NOTIFY layoutChanged)
    Q_PROPERTY(bool pressed READ pressed NOTIFY pressedChanged)

public:
    explicit PlaybackItem(QQuickItem* parent = nullptr);
    PlaybackModel* model() const { return m_model; }
    WaveformViewportModel* viewport() const { return m_viewport; }
    void setModel(PlaybackModel* model);
    void setViewport(WaveformViewportModel* viewport);
    QRectF attackRect() const;
    QRectF fullRect() const;
    bool pressed() const { return m_pressed; }
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void modelChanged();
    void viewportChanged();
    void layoutChanged();
    void pressedChanged();
    void feedback(QString text, QVariantMap hints);

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;
    void hoverEnterEvent(QHoverEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;

private:
    void synchronize();
    void setPressed(bool pressed);
    void forward(QMouseEvent* event);
    bool captureCurrent() const;

    bool m_pressed {};
    std::uint64_t m_bindingSerial {};
    std::uint64_t m_captureSerial {};
    std::uint64_t m_captureEpoch {};
    QPointer<PlaybackModel> m_capturedModel;
    PlaybackPresentation::Controls m_controls;
    std::optional<PlaybackPresentation::Frame> m_frame;
    QImage m_eye;
    QPointer<PlaybackModel> m_model;
    QPointer<WaveformViewportModel> m_viewport;
};

}
