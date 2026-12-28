#pragma once

#include <memory>
#include <vector>

#include <QColor>
#include <QPointer>
#include <QPolygonF>

#include "../SurfaceOverlaySource.h"
#include "../WaveformViewportModel.h"
#include "GuideTagPaint.h"

#include "ObservedPaintedItem.h"

namespace CycleQt {

// Literal toolkit submission of shared surface strokes or the later tag pass.
class SurfaceOverlayItem : public ObservedPaintedItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::SurfaceOverlaySource* source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(bool tagsOnly READ tagsOnly WRITE setTagsOnly NOTIFY tagsOnlyChanged)
    Q_PROPERTY(qulonglong projections READ projections NOTIFY frameChanged)

public:
    explicit SurfaceOverlayItem(QQuickItem* parent = nullptr);
    SurfaceOverlaySource* source() const { return m_source; }
    WaveformViewportModel* viewport() const { return m_viewport; }
    bool tagsOnly() const { return m_tagsOnly; }
    qulonglong projections() const { return m_projections; }
    std::shared_ptr<const SurfaceOverlayPresentation::Frame> frame() const { return m_frame; }
    void setSource(SurfaceOverlaySource* source);
    void setViewport(WaveformViewportModel* viewport);
    void setTagsOnly(bool tagsOnly);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void sourceChanged();
    void viewportChanged();
    void tagsOnlyChanged();
    void frameChanged();

private:
    struct Stroke {
        QPolygonF positions;
        QColor colour;
        float width {};
        bool smooth {};
        bool strip {};
    };

    void synchronizeSource();
    void projectFrame();
    void preparePaint();

    QPointer<SurfaceOverlaySource> m_source;
    QPointer<WaveformViewportModel> m_viewport;
    std::shared_ptr<const SurfaceOverlayProduct> m_product;
    std::shared_ptr<const SurfaceOverlayPresentation::Prepared> m_projected;
    std::shared_ptr<const SurfaceOverlayPresentation::Frame> m_frame;
    ViewportGeometry::Bounds m_bounds { 0, 0 };
    ZoomRect m_zoom;
    std::vector<Stroke> m_strokes;
    GuideTagPaint m_tagPaint;
    qulonglong m_sourceSerial {};
    qulonglong m_readSerial {};
    qulonglong m_projections {};
    int m_oppositeCube { -1 };
    int m_pointScale {};
    bool m_tagsOnly {};
    bool m_haveProjection {};
    bool m_visible {};
};

}
