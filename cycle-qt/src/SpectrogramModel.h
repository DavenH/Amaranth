#pragma once

#include <memory>
#include <vector>

#include <UI/ColorGradient.h>

#include "ColumnSurfaceSource.h"
#include "GraphicProductsModel.h"
#include "NumericCurveSource.h"
#include "domain/PresetSession.h"

class CycleEngineBootstrap;
class Settings;

namespace CycleQt {

// View-only projection of the shared prepared products. The borrowing coordinator
// outlives this model; scheduling and DSP ownership never enter the renderer.
class SpectrogramModel final :
        public ColumnSurfaceSource
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(CycleQt::NumericCurveSource* source READ source CONSTANT)
    Q_PROPERTY(CycleQt::GraphicProductsModel* products READ products CONSTANT)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(qulonglong surfaceBuilds READ surfaceBuilds NOTIFY changed)

public:
    SpectrogramModel(CycleEngineBootstrap& engine, PresetSession& session,
                     GraphicProductsModel& products, QObject* parent = nullptr);
    ~SpectrogramModel() override;

    NumericCurveSource* source() { return &m_metadata; }
    GraphicProductsModel* products() const { return &m_products; }
    QString title() const;
    qulonglong surfaceBuilds() const { return m_surfaceBuilds; }

    std::shared_ptr<const ColumnSurfacePresentation::Product> projectSurface(
            const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) override;

Q_SIGNALS:
    void changed();

private:
    void sessionChanged(unsigned) override {}
    void vertexDisplayChanged() override;
    void publishColumns();
    void publishMetadata();

    int m_columnAxis {};
    qulonglong m_surfaceBuilds {};
    NumericCurveSource m_metadata;
    std::shared_ptr<const GraphicProductsSource::Columns> m_columns;
    std::vector<Column> m_columnViews;
    ColorGradient m_magnitudePalette;
    ColorGradient m_phasePalette;
    ColumnSurfacePresentation::Builder m_surfaceBuilder;
    std::shared_ptr<const ColumnSurfacePresentation::Product> m_surface;
    ViewportGeometry::Bounds m_projectedBounds { 0, 0 };
    ZoomRect m_projectedZoom;
    ViewportGeometry::HorizontalGrid m_grid;
    GraphicProductsModel& m_products;
    Settings& m_settings;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
};

}
