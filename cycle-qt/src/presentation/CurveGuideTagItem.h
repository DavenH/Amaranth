#pragma once

#include <memory>

#include <QPointer>

#include <UI/Presentation/CurveGuideTagPresentation.h>

#include "../NumericCurveSource.h"
#include "../WaveformViewportModel.h"
#include "GuideTagPaint.h"

#include "ObservedPaintedItem.h"

namespace CycleQt {

// Reprojects owning curve tag facts; input, topology and source preparation stay outside paint.
class CurveGuideTagItem : public ObservedPaintedItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::NumericCurveSource* source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(qulonglong projections READ projections NOTIFY frameChanged)

public:
    explicit CurveGuideTagItem(QQuickItem* parent = nullptr);

    NumericCurveSource* source() const { return m_source; }
    WaveformViewportModel* viewport() const { return m_viewport; }
    qulonglong projections() const { return m_projections; }
    std::shared_ptr<const CurveGuideTagPresentation::Frame> frame() const { return m_frame; }
    void setSource(NumericCurveSource* source);
    void setViewport(WaveformViewportModel* viewport);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void sourceChanged();
    void viewportChanged();
    void frameChanged();

private:
    void projectFrame();
    void clearFrame();

    QPointer<NumericCurveSource> m_source;
    QPointer<WaveformViewportModel> m_viewport;
    std::shared_ptr<const CurveGuideTagPresentation::Prepared> m_projected;
    std::shared_ptr<const CurveGuideTagPresentation::Frame> m_frame;
    ViewportGeometry::Bounds m_bounds { 0, 0 };
    ZoomRect m_zoom;
    GuideTagPaint m_tagPaint;
    qulonglong m_sourceSerial {};
    qulonglong m_viewportSerial {};
    qulonglong m_projections {};
    int m_pointScale {};
    bool m_haveProjection {};
};

}
