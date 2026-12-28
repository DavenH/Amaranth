#include <utility>

#include <QPointer>

#include <App/AppConstants.h>
#include <App/CycleEngineBootstrap.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/SpectrogramPresentation.h>
#include <Util/CycleEnums.h>

#include "SpectrogramModel.h"

namespace CycleQt {
namespace {
    bool sameBounds(const ViewportGeometry::Bounds& a, const ViewportGeometry::Bounds& b) {
        return a.width == b.width && a.height == b.height && a.paddingLeft == b.paddingLeft
                && a.paddingRight == b.paddingRight && a.verticalPadding == b.verticalPadding;
    }

    CurveViewportPresentation presentation(CycleEngineBootstrap& engine) {
        const float margin = static_cast<float>(engine.repository().get<AppConstants>("AppConstants")
                .getRealAppConstant(Constants::SpectralMargin));
        return SpectrogramPresentation::viewport(margin);
    }
}

SpectrogramModel::SpectrogramModel(CycleEngineBootstrap& engine, PresetSession& session,
                                 GraphicProductsModel& products, QObject* parent) :
        ColumnSurfaceSource (parent)
    ,   m_metadata          (presentation(engine), this)
    ,   m_products          (products)
    ,   m_settings          (engine.repository().get<Settings>("Settings")) {
    setObjectName(QStringLiteral("spectrogramModel"));
    SpectrogramPresentation::readPalettes(m_magnitudePalette, m_phasePalette);
    connect(&products, &GraphicProductsModel::columnsChanged, this, &SpectrogramModel::publishColumns);
    connect(&products, &GraphicProductsModel::positionChanged, this, &SpectrogramModel::publishMetadata);
    m_sessionSubscription = session.subscribe(*this);
    publishColumns();
}

SpectrogramModel::~SpectrogramModel() = default;

void SpectrogramModel::vertexDisplayChanged() {
    const bool drawScales = m_settings.getGlobalSetting(AppSettings::DrawScales) != 0;
    m_metadata.publishState({ m_metadata.state().active, drawScales });
}

void SpectrogramModel::publishColumns() {
    // Keep the old owner alive until its numeric Buffer aliases are retired.
    const auto previous = std::exchange(m_columns, m_products.columns());
    m_columnViews.clear();
    m_surface.reset();
    m_columnAxis = m_products.morph().primaryAxis;
    if (m_columns != nullptr) {
        m_columnViews.reserve(m_columns->records.size());
        for (const auto& record : m_columns->records) {
            // The shared builder only reads these retained, owning numeric samples.
            auto* values = const_cast<float*>(m_columns->samples.data() + record.offset);
            m_columnViews.emplace_back(values, record.count, record.x, record.midiKey);
        }
    }
    const QPointer<SpectrogramModel> alive(this);
    publishMetadata();
    if (alive) {
        Q_EMIT columnsChanged();
    }
    if (alive) {
        Q_EMIT changed();
    }
}

void SpectrogramModel::publishMetadata() {
    const auto& ramp = m_products.harmonicRamp(m_products.morph().midiKey());
    if (auto minor = SpectrogramPresentation::minorLines({ const_cast<float*>(ramp.data()), int(ramp.size()) })) {
        m_grid.minor = std::move(*minor);
    }
    CurveMetadata metadata;
    metadata.horizontalGrid = m_grid;
    m_metadata.publishLayers({}, { true, m_settings.getGlobalSetting(AppSettings::DrawScales) != 0 }, std::move(metadata));
}

std::shared_ptr<const ColumnSurfacePresentation::Product> SpectrogramModel::projectSurface(
        const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    if (m_columns == nullptr) {
        return nullptr;
    }
    if (m_surface != nullptr && sameBounds(bounds, m_projectedBounds) && zoom == m_projectedZoom) {
        return m_surface;
    }
    auto style = SpectrogramPresentation::style(0).surface;
    style.adjustColumns = m_columnAxis == Vertex::Red;
    auto& palette = m_columns->magnitude ? m_magnitudePalette : m_phasePalette;
    ColumnSurfacePresentation::Input input { m_columnViews, palette.getPixels(), bounds, zoom, style,
        [this](int key) -> Buffer<float> {
            const auto& ramp = m_products.harmonicRamp(key);
            return { const_cast<float*>(ramp.data()), int(ramp.size()) };
        }
    };
    auto product = std::make_shared<ColumnSurfacePresentation::Product>();
    m_surfaceBuilder.build(input, *product);
    m_projectedBounds = bounds;
    m_projectedZoom = zoom;
    m_surface = std::move(product);
    ++m_surfaceBuilds;
    const auto retained = m_surface;
    Q_EMIT changed();
    return retained;
}

QString SpectrogramModel::title() const {
    const auto facts = SpectrogramPresentation::style(0);
    const bool magnitude = m_columns != nullptr ? m_columns->magnitude
            : m_settings.getGlobalSetting(AppSettings::MagnitudeDrawMode) != 0;
    return QString::fromUtf8(magnitude ? facts.magnitudeTitle : facts.phaseTitle);
}

}
