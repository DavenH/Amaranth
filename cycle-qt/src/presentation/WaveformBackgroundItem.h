#pragma once

#include <memory>

#include <QPointer>
#include <QQuickPaintedItem>

#include "../WaveformViewportModel.h"

namespace CycleQt {

class WaveformBackgroundItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(qulonglong backgroundUpdates READ backgroundUpdates NOTIFY backgroundChanged)
    Q_PROPERTY(bool foreground READ foreground WRITE setForeground NOTIFY foregroundChanged)

public:
    explicit WaveformBackgroundItem(QQuickItem* parent = nullptr);

    WaveformViewportModel* viewport() const { return m_viewport.data(); }
    qulonglong backgroundUpdates() const { return m_backgroundUpdates; }
    bool foreground() const { return m_foreground; }
    void setViewport(WaveformViewportModel* viewport);
    void setForeground(bool foreground);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void viewportChanged();
    void backgroundChanged();
    void foregroundChanged();

private:
    void synchronizeBackground();

    bool m_foreground {};
    qulonglong m_backgroundUpdates {};
    QPointer<WaveformViewportModel> m_viewport;
    std::shared_ptr<const ViewportPresentation::Background> m_background;
};

}
