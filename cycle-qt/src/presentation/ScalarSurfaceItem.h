#pragma once

#include <memory>

#include <QPointer>
#include <QQuickItem>

#include <Updating/GraphicPreparationObservation.h>

#include "../ScalarSurfaceSource.h"
#include "../WaveformViewportModel.h"

namespace CycleQt {

struct ScalarSurfaceRenderCounters;

class ScalarSurfaceItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::ScalarSurfaceSource* source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(qulonglong sourceReads READ sourceReads NOTIFY frameChanged)
    Q_PROPERTY(qulonglong projectionBuilds READ projectionBuilds NOTIFY frameChanged)
    Q_PROPERTY(qulonglong geometryUploads READ geometryUploads)
    Q_PROPERTY(qulonglong textureUploads READ textureUploads)
    Q_PROPERTY(qulonglong heightPreparations READ heightPreparations)
    Q_PROPERTY(qulonglong heightValuesPrepared READ heightValuesPrepared)
    Q_PROPERTY(qulonglong paletteUploads READ paletteUploads)
    Q_PROPERTY(qulonglong textureAllocations READ textureAllocations)
    // Last native resource result: 0 unknown, 1 RGBA32F ready, 2 unsupported.
    Q_PROPERTY(int textureStatus READ textureStatus)

public:
    explicit ScalarSurfaceItem(QQuickItem* parent = nullptr);
    ~ScalarSurfaceItem() override;

    ScalarSurfaceSource* source() const { return m_source.data(); }
    WaveformViewportModel* viewport() const { return m_viewport.data(); }
    std::shared_ptr<const ScalarSurfacePresentation::Frame> frame() const { return m_frame; }
    qulonglong sourceReads() const { return m_sourceReads; }
    qulonglong projectionBuilds() const { return m_projectionBuilds; }
    qulonglong geometryUploads() const;
    qulonglong textureUploads() const;
    qulonglong heightPreparations() const;
    qulonglong heightValuesPrepared() const;
    qulonglong paletteUploads() const;
    qulonglong textureAllocations() const;
    int textureStatus() const;
    void setSource(ScalarSurfaceSource* source);
    void setViewport(WaveformViewportModel* viewport);
    // GUI setup only. Render callbacks receive copied packet facts, never this item.
    void setRenderObservation(const GraphicPreparationObservation::Handle& observation);

Q_SIGNALS:
    void sourceChanged();
    void viewportChanged();
    void frameChanged();

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    void synchronizeSource();
    void projectFrame();
    void publishFrame(std::shared_ptr<const ScalarSurfacePresentation::Frame> frame);

    GraphicPreparationObservation::Handle m_renderObservation;
    GraphicPreparationObservation::Handle m_frameObservation;
    qulonglong m_sourceSerial {};
    qulonglong m_sourceReads {};
    qulonglong m_projectionBuilds {};
    QSizeF m_size;
    ViewportGeometry::Bounds m_projectedBounds { 0, 0 };
    ZoomRect m_projectedZoom;
    QPointer<ScalarSurfaceSource> m_source;
    QPointer<WaveformViewportModel> m_viewport;
    std::shared_ptr<const ScalarSurfacePresentation::Recipe> m_recipe;
    std::shared_ptr<const ScalarSurfacePresentation::Frame> m_frame;
    std::shared_ptr<ScalarSurfaceRenderCounters> m_counters;
};

}
