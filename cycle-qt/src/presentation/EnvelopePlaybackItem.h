#pragma once

#include <optional>

#include <QPointer>
#include <QQuickItem>

#include <UI/Presentation/PlaybackPresentation.h>

#include "../WaveformViewportModel.h"

namespace CycleQt {

// Two retained scene-graph vertices consume an owning projected cursor recipe.
class EnvelopePlaybackItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(float position READ playbackPosition WRITE setPlaybackPosition NOTIFY positionChanged)

public:
    explicit EnvelopePlaybackItem(QQuickItem* parent = nullptr);

    WaveformViewportModel* viewport() const { return m_viewport; }
    float playbackPosition() const { return m_position; }
    void setViewport(WaveformViewportModel* viewport);
    void setPlaybackPosition(float position);

Q_SIGNALS:
    void viewportChanged();
    void positionChanged();

protected:
    QSGNode* updatePaintNode(QSGNode* previous, UpdatePaintNodeData* data) override;

private:
    void projectFrame();

    float m_position {};
    QPointer<WaveformViewportModel> m_viewport;
    std::optional<PlaybackPresentation::EnvelopeCursor> m_frame;
};

}
