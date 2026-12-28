#pragma once

#include <memory>

#include <QPointer>
#include <QQuickItem>

#include "../WaveformProcessedSource.h"
#include "../WaveformViewportModel.h"

namespace CycleQt {

class WaveformProcessedItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::WaveformProcessedSource* source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(bool hovered READ hovered WRITE setHovered NOTIFY hoveredChanged)
    Q_PROPERTY(QQuickItem* outlineLayer READ outlineLayer CONSTANT)
    Q_PROPERTY(QQuickItem* historyLayer READ historyLayer CONSTANT)
    Q_PROPERTY(qulonglong sourceReads READ sourceReads NOTIFY frameChanged)
    Q_PROPERTY(qulonglong projectionBuilds READ projectionBuilds NOTIFY frameChanged)

public:
    explicit WaveformProcessedItem(QQuickItem* parent = nullptr);
    ~WaveformProcessedItem() override;

    WaveformProcessedSource* source() const { return m_source.data(); }
    WaveformViewportModel* viewport() const { return m_viewport.data(); }
    bool hovered() const { return m_hovered; }
    QQuickItem* outlineLayer() const;
    QQuickItem* historyLayer() const;
    qulonglong sourceReads() const { return m_sourceReads; }
    qulonglong projectionBuilds() const { return m_projectionBuilds; }
    std::shared_ptr<const WaveformProcessedPresentation::Frame> frame() const { return m_frame; }
    std::shared_ptr<const WaveformWaterfallPresentation::Frame> waterfallFrame() const { return m_waterfallFrame; }
    void setSource(WaveformProcessedSource* source);
    void setViewport(WaveformViewportModel* viewport);
    void setHovered(bool hovered);

Q_SIGNALS:
    void sourceChanged();
    void viewportChanged();
    void hoveredChanged();
    void frameChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    struct Layers;

    void synchronizeSource();
    void projectFrame();
    void publishFrame(std::shared_ptr<const WaveformProcessedPresentation::Frame> frame,
                      std::shared_ptr<const WaveformWaterfallPresentation::Frame> waterfall);

    bool m_hovered {};
    qulonglong m_sourceSerial {};
    qulonglong m_sourceReads {};
    qulonglong m_projectionBuilds {};
    QPointer<WaveformProcessedSource> m_source;
    QPointer<WaveformViewportModel> m_viewport;
    WaveformProcessedPresentation::State m_state;
    std::shared_ptr<const WaveformProcessedPresentation::Prepared> m_prepared;
    std::shared_ptr<const WaveformWaterfallPresentation::Prepared> m_waterfall;
    std::shared_ptr<const WaveformProcessedPresentation::Frame> m_frame;
    std::shared_ptr<const WaveformWaterfallPresentation::Frame> m_waterfallFrame;
    std::unique_ptr<Layers> m_layers;
};

}
