#pragma once

#include <memory>

#include <QPointer>
#include <QQuickItem>
#include <QVariantList>

#include "../Spectrum2DSource.h"
#include "../WaveformViewportModel.h"

namespace CycleQt {

class Spectrum2DItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(CycleQt::Spectrum2DSource* source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(CycleQt::WaveformViewportModel* viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(QVariantList scaleTicks READ scaleTicks NOTIFY scaleTicksChanged)
    Q_PROPERTY(qulonglong projectionBuilds READ projectionBuilds NOTIFY frameChanged)
    Q_PROPERTY(qulonglong sourceReads READ sourceReads NOTIFY frameChanged)

public:
    explicit Spectrum2DItem(QQuickItem* parent = nullptr);
    ~Spectrum2DItem() override;

    Spectrum2DSource* source() const { return m_source.data(); }
    WaveformViewportModel* viewport() const { return m_viewport.data(); }
    QVariantList scaleTicks() const { return m_scaleTicks; }
    qulonglong projectionBuilds() const { return m_projectionBuilds; }
    qulonglong sourceReads() const { return m_sourceReads; }
    std::shared_ptr<const Spectrum2DPresentation::Frame> frame() const { return m_frame; }
    void setSource(Spectrum2DSource* source);
    void setViewport(WaveformViewportModel* viewport);

Q_SIGNALS:
    void sourceChanged();
    void viewportChanged();
    void frameChanged();
    void scaleTicksChanged();

protected:
    void geometryChange(const QRectF& next, const QRectF& previous) override;

private:
    struct Layers;

    void synchronizeSource();
    void synchronizeHover();
    void projectFrame();
    void publishFrame(std::shared_ptr<const Spectrum2DPresentation::Frame> frame);

    qulonglong m_sourceSerial {};
    qulonglong m_sourceReads {};
    qulonglong m_projectionBuilds {};
    Spectrum2DPresentation::State m_hover;
    QPointer<Spectrum2DSource> m_source;
    QPointer<WaveformViewportModel> m_viewport;
    std::shared_ptr<const Spectrum2DPresentation::Prepared> m_prepared;
    std::shared_ptr<const Spectrum2DPresentation::Frame> m_frame;
    std::unique_ptr<Layers> m_layers;
    QVariantList m_scaleTicks;
};

}
