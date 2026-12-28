#include <limits>
#include <utility>
#include <vector>

#include <QMetaObject>

#include <App/CycleEngineBootstrap.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/WaveformSurfacePresentation.h>
#include <Util/CycleEnums.h>

#include "WaveformSurfaceModel.h"
#include "GraphicProductsModel.h"

namespace CycleQt {
namespace {
    bool sameBounds(const ViewportGeometry::Bounds& a, const ViewportGeometry::Bounds& b) {
        return a.width == b.width && a.height == b.height && a.paddingLeft == b.paddingLeft
                && a.paddingRight == b.paddingRight && a.verticalPadding == b.verticalPadding;
    }
}

class WaveformSurfaceModel::FallbackSource final : public ColumnSurfaceSource {
public:
    FallbackSource(GraphicProductsModel& products, QObject* parent) :
            ColumnSurfaceSource (parent)
        ,   m_products          (&products) {
    }

    bool bind(std::shared_ptr<const GraphicProductsSource::TimeColumns> columns, int savedStyle) {
        const bool styleChanged = ScalarSurfaceMaterial::timeSurfaceStyleFromIndex(savedStyle)
                != ScalarSurfaceMaterial::timeSurfaceStyleFromIndex(m_savedStyle);
        if (columns == m_columns && (columns == nullptr || !styleChanged)) {
            m_savedStyle = savedStyle;
            return false;
        }
        const bool dataChanged = columns != m_columns;
        const auto previous = std::exchange(m_columns, std::move(columns));
        m_surface.reset();
        if (dataChanged) {
            bindViews();
            m_detailReduced = m_columns != nullptr && m_columns->detailReduced;
        }
        m_savedStyle = savedStyle;
        if (m_columns != nullptr) {
            if (m_palette == nullptr || styleChanged) {
                m_palette = std::make_unique<ColorGradient>();
                WaveformSurfacePresentation::readPalette(*m_palette, savedStyle);
            }
        } else {
            m_palette.reset();
            m_builder.clear();
        }
        return true;
    }

    void notify() {
        Q_EMIT columnsChanged();
    }

    std::shared_ptr<const ColumnSurfacePresentation::Product> projectSurface(
            const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) override {
        if (m_columns == nullptr) {
            return nullptr;
        }
        const bool detailReduced = m_products != nullptr ? m_products->timeDetailReduced() : m_detailReduced;
        if (m_surface != nullptr && sameBounds(bounds, m_bounds) && zoom == m_zoom
                && detailReduced == m_detailReduced) {
            return m_surface;
        }
        auto style = WaveformSurfacePresentation::style().surface;
        style.reducedDetail = detailReduced;
        const ColumnSurfacePresentation::Input input { m_views, m_palette->getPixels(), bounds, zoom, style, {} };
        auto surface = std::make_shared<ColumnSurfacePresentation::Product>();
        m_builder.build(input, *surface);
        m_bounds = bounds;
        m_zoom = zoom;
        m_detailReduced = detailReduced;
        m_surface = std::move(surface);
        return m_surface;
    }

private:
    void bindViews() {
        m_views.clear();
        if (m_columns == nullptr) {
            return;
        }
        m_views.reserve(m_columns->records.size());
        for (const auto& record : m_columns->records) {
            // The mature builder reads these aliases; the owning DTO is retained above.
            auto* values = const_cast<float*>(m_columns->samples.data() + record.offset);
            m_views.emplace_back(values, record.count, record.x, record.midiKey);
        }
    }

    bool m_detailReduced {};
    int m_savedStyle {};
    ViewportGeometry::Bounds m_bounds { 0, 0 };
    ZoomRect m_zoom;
    std::shared_ptr<const GraphicProductsSource::TimeColumns> m_columns;
    std::vector<Column> m_views;
    std::unique_ptr<ColorGradient> m_palette;
    ColumnSurfacePresentation::Builder m_builder;
    std::shared_ptr<const ColumnSurfacePresentation::Product> m_surface;
    QPointer<GraphicProductsModel> m_products;
};

WaveformSurfaceModel::WaveformSurfaceModel(CycleEngineBootstrap& engine, PresetSession& session,
                                         GraphicProductsModel& products, QObject* parent) :
        ScalarSurfaceSource (parent)
    ,   m_metadata          (WaveformSurfacePresentation::viewport(), this)
    ,   m_fallback          (std::make_unique<FallbackSource>(products, this))
    ,   m_products          (&products)
    ,   m_settings          (engine.repository().get<Settings>("Settings")) {
    setObjectName(QStringLiteral("waveformSurfaceModel"));
    m_completionSubscription = products.subscribeAuthored(*this,
            [this](const Round& round) { prepareCompleted(round); },
            [this](const Round& round) { publishCompleted(round); });
    connect(&products, &QObject::destroyed, this, [this] {
        m_completionSubscription.reset();
        m_receipt.reset();
        m_products = nullptr;
        queueRefresh();
    });
    m_sessionSubscription = session.subscribe(*this);
    queueRefresh();
}

WaveformSurfaceModel::~WaveformSurfaceModel() {
    m_completionSubscription.reset();
    m_sessionSubscription.reset();
}

QString WaveformSurfaceModel::title() const {
    return QString::fromUtf8(WaveformSurfacePresentation::style().title);
}

ColumnSurfaceSource* WaveformSurfaceModel::fallbackSource() const {
    return m_fallback.get();
}

WaveformSurfaceModel::Layout WaveformSurfaceModel::layout(const GraphicProductsSource::TimeColumns& columns) {
    if (columns.records.size() < 2) {
        return Layout::Empty;
    }
    if (columns.records.size() > std::size_t(std::numeric_limits<int>::max())
            || columns.samples.size() > std::size_t(std::numeric_limits<int>::max())
            || !(columns.records.front().x < columns.records.back().x)) {
        return Layout::Invalid;
    }
    std::size_t offset = 0;
    bool rectangular = true;
    const int rows = columns.records.front().count;
    for (const auto& record : columns.records) {
        if (record.count < 2 || record.offset != offset
                || std::size_t(record.count) > columns.samples.size() - offset) {
            return Layout::Invalid;
        }
        rectangular &= record.count == rows;
        offset += std::size_t(record.count);
    }
    if (offset != columns.samples.size()) {
        return Layout::Invalid;
    }
    return rectangular ? Layout::Rectangular : Layout::Ragged;
}

void WaveformSurfaceModel::vertexDisplayChanged() {
    const bool drawScales = m_settings.getGlobalSetting(AppSettings::DrawScales) != 0;
    m_metadata.publishState({ m_metadata.state().active, drawScales });
}

void WaveformSurfaceModel::queueRefresh() {
    if (m_refreshQueued) {
        return;
    }
    m_refreshQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        // A queued successor does not invalidate the completed owning columns.
        refresh();
    }, Qt::QueuedConnection);
}

void WaveformSurfaceModel::refresh() {
    const auto columns = m_products ? m_products->timeColumns() : nullptr;
    const int style = m_products ? m_products->timeSurfaceStyle() : m_savedStyle;
    const int active = m_products ? m_products->activeTimeLayers() : 0;
    const bool scales = m_products ? m_settings.getGlobalSetting(AppSettings::DrawScales) != 0
            : m_metadata.state().drawScales;
    const auto round = m_products ? m_products->completedPublication() : Round {};
    if (m_products && !round) {
        m_products->requestAuthoredRefresh();
        return;
    }
    install(columns, style, active, scales, round);
    publish(*m_receipt);
}

void WaveformSurfaceModel::prepareCompleted(const Round& round) {
    if (!m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    install(round->timeColumns, m_products->timeSurfaceStyle(), m_products->activeTimeLayers(),
            m_settings.getGlobalSetting(AppSettings::DrawScales) != 0, round);
}

void WaveformSurfaceModel::publishCompleted(const Round& round) {
    if (m_receipt && m_receipt->round == round && m_products && m_products->isCurrentRound(round)) {
        publish(*m_receipt);
    }
}

void WaveformSurfaceModel::install(std::shared_ptr<const GraphicProductsSource::TimeColumns> columns,
                                 int style, int activeLayers, bool drawScales, const Round& round) {
    ++m_publicationPulls;
    const bool visible = columns && WaveformSurfacePresentation::shouldDrawGrid(columns->stage, activeLayers);
    const bool changed = prepareSurface(std::move(columns), style, visible, round);
    m_fallbackPending |= changed && m_fallback->bind(m_ragged ? m_columns : nullptr, style);
    m_surfacePending |= changed;
    const auto metadata = m_metadata.installLayers({}, { m_visible, drawScales });
    m_changedPending |= changed || metadata.numeric;
    m_receipt = Receipt { round, metadata };
}

bool WaveformSurfaceModel::prepareSurface(
        std::shared_ptr<const GraphicProductsSource::TimeColumns> columns, int style, bool visible, const Round& round) {
    const bool styleChanged = ScalarSurfaceMaterial::timeSurfaceStyleFromIndex(style)
            != ScalarSurfaceMaterial::timeSurfaceStyleFromIndex(m_savedStyle);
    if (m_columns == columns && !styleChanged && m_visible == visible) {
        m_savedStyle = style;
        return false;
    }
    if (m_columns != columns) {
        m_layout = columns != nullptr ? layout(*columns) : Layout::Empty;
    }
    m_columns = std::move(columns);
    m_savedStyle = style;
    m_visible = visible;
    m_recipe.reset();
    m_ragged = visible && m_layout == Layout::Ragged;
    if (visible && m_layout == Layout::Rectangular) {
        retainScalarRecipe(round);
    }
    return true;
}

void WaveformSurfaceModel::retainScalarRecipe(const Round& round) {
    auto observation = m_observation;
    if (observation && round) {
        observation.facts.morphGeneration = round->morph.generation;
        observation.facts.loadGeneration = round->loadGeneration;
        observation.facts.width = m_products ? m_products->preparationWidth() : int(m_columns->records.size());
        observation.facts.viewStage = m_columns->stage;
        observation.facts.primaryAxis = round->morph.primaryAxis;
    }
    const GraphicPreparationObservation::Span span(observation, GraphicPreparationObservation::Phase::ScalarRecipe);
    const auto& records = m_columns->records;
    const auto facts = WaveformSurfacePresentation::style().surface;
    const auto material = ScalarSurfaceMaterial::forTimeStyle(
            ScalarSurfaceMaterial::timeSurfaceStyleFromIndex(m_savedStyle));
    const ScalarSurfacePresentation::Input input { nullptr, 0,
        int(records.size()), records.front().count, records.front().x, records.back().x,
        material, facts.valueScale, facts.valueOffset };
    ++m_scalarRecipes;
    m_scalarRecipeValues += m_columns->samples.size();
    const std::shared_ptr<const std::vector<float>> values(m_columns, &m_columns->samples);
    auto recipe = std::make_shared<const ScalarSurfacePresentation::Recipe>(
            ScalarSurfacePresentation::makeRecipe(values, input));
    if (recipe->isValid()) {
        m_recipe = std::move(recipe);
    }
}

void WaveformSurfaceModel::publish(const Receipt& receipt) {
    const auto publication = receipt;
    const QPointer<WaveformSurfaceModel> alive(this);
    const auto current = [&] {
        return alive && m_receipt && m_receipt->round == publication.round
                && m_receipt->metadata.revision == publication.metadata.revision
                && (!publication.round || (m_products && m_products->isCurrentRound(publication.round)));
    };
    if (!current()) {
        return;
    }
    m_metadata.notify(publication.metadata);
    if (!current()) {
        return;
    }
    if (std::exchange(m_fallbackPending, false)) {
        m_fallback->notify();
    }
    if (!current()) {
        return;
    }
    if (std::exchange(m_surfacePending, false)) {
        Q_EMIT surfaceChanged();
    }
    if (current() && std::exchange(m_changedPending, false)) {
        Q_EMIT changed();
    }
}

}
