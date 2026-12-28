#pragma once

#include <atomic>
#include <memory>

#include <QPointer>
#include <QQuickItem>
#include <QSizeF>

#include <Updating/GraphicPreparationObservation.h>

#include "../ColumnSurfaceSource.h"
#include "../WaveformViewportModel.h"

namespace CycleQt {

class ColumnSurfaceItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::ColumnSurfaceSource* source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(qulonglong projectionRequests READ projectionRequests NOTIFY surfaceChanged)
    Q_PROPERTY(qulonglong geometryUploads READ geometryUploads)

public:
    explicit ColumnSurfaceItem(QQuickItem* parent = nullptr);

    ColumnSurfaceSource* source() const { return m_source.data(); }
    WaveformViewportModel* viewport() const { return m_viewport.data(); }
    std::shared_ptr<const ColumnSurfacePresentation::Product> product() const { return m_product; }
    qulonglong projectionRequests() const { return m_projectionRequests; }
    qulonglong geometryUploads() const { return m_geometryUploads.load(std::memory_order_relaxed); }
    void setSource(ColumnSurfaceSource* source);
    void setViewport(WaveformViewportModel* viewport);
    // One exclusive GUI observer; detach before item/window teardown.
    void setSyncObservation(const GraphicPreparationObservation::Handle& observation);

Q_SIGNALS:
    void sourceChanged();
    void viewportChanged();
    void surfaceChanged();

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void synchronizeSurface();

    GraphicPreparationObservation::Handle m_syncObservation;
    qulonglong m_projectionRequests {};
    qulonglong m_projectionSerial {};
    std::atomic<qulonglong> m_geometryUploads {};
    QSizeF m_size;
    QPointer<ColumnSurfaceSource> m_source;
    QPointer<WaveformViewportModel> m_viewport;
    std::shared_ptr<const ColumnSurfacePresentation::Product> m_product;
};

}
