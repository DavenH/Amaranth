#include <algorithm>
#include <array>
#include <utility>

#include <QPointer>

#include <App/CycleEngineBootstrap.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/EnvelopeSurfacePresentation.h>
#include <Util/CycleEnums.h>

#include "EnvelopeSurfaceModel.h"
#include "GraphicProductsModel.h"
#include "domain/EnvelopeSurfaceAuthoring.h"

namespace CycleQt {
namespace {

bool sameInputMorph(const MorphPosition& a, const MorphPosition& b, int primary) {
    constexpr std::array<int, 3> dimensions { Vertex::Time, Vertex::Red, Vertex::Blue };
    return std::all_of(dimensions.begin(), dimensions.end(), [&a, &b, primary](int dimension) {
        return a.depthAt(dimension) == b.depthAt(dimension)
                && (dimension == primary || (a[dimension].getCurrentValue() == b[dimension].getCurrentValue()
                        && a[dimension].getTargetValue() == b[dimension].getTargetValue()));
    });
}

bool sameBounds(const ViewportGeometry::Bounds& a, const ViewportGeometry::Bounds& b) {
    return a.width == b.width && a.height == b.height && a.paddingLeft == b.paddingLeft
            && a.paddingRight == b.paddingRight && a.verticalPadding == b.verticalPadding;
}

}

EnvelopeSurfaceModel::EnvelopeSurfaceModel(CycleEngineBootstrap& engine, PresetSession& session,
        GraphicProductsModel& products, QObject* parent) :
        ColumnSurfaceSource (parent)
    ,   m_settings          (engine.repository().get<Settings>("Settings"))
    ,   m_library           (engine.repository().get<MeshLibrary>("MeshLibrary"))
    ,   m_morph             (engine.morphDocument())
    ,   m_input             (session.envelopeSurfaceAuthoring())
    ,   m_graphics          (engine.repository())
    ,   m_metadata          (EnvelopeSurfacePresentation::viewport(), this)
    ,   m_products          (&products) {
    m_metadataLifetime = &m_metadata;
    setObjectName(QStringLiteral("envelopeSurfaceModel"));
    EnvelopeSurfacePresentation::readPalette(m_palette);
    m_sessionSubscription = session.subscribe(*this);
    m_morphSubscription = m_morph.subscribe(*this);
    m_meshSubscription = m_library.subscribe(*this);
    m_completionSubscription = products.subscribeAuthored(*this,
            [this](const Round& round) { prepareCompleted(round); },
            [this](const Round& round) { publishCompleted(round); });
    connect(&products, &QObject::destroyed, this, [this] {
        m_completionSubscription.reset();
        m_products = nullptr;
        m_notice.reset();
        m_inputColumns.reset();
        m_input.retireInput();
    });
    const QPointer<EnvelopeSurfaceModel> alive(this);
    m_input.setPreparation([alive] { return alive && alive->inputReady(); },
            [alive](bool restoring) { return alive ? alive->prepareInput(restoring) : nullptr; }, [alive] {
        if (alive && alive->m_metadataLifetime) {
            alive->m_inputColumns.reset();
        }
    }, [alive](const auto& target, const Mesh* expected) -> std::optional<Rasterization::SnapshotView> {
        return alive ? alive->constructionSnapshot(target, expected) : std::nullopt;
    });
    queueRefresh();
}

EnvelopeSurfaceModel::~EnvelopeSurfaceModel() {
    m_completionSubscription.reset();
    m_metadataLifetime = nullptr;
    m_inputColumns.reset();
    m_input.retireInput();
}

int EnvelopeSurfaceModel::currentGroup() const {
    return m_settings.getGlobalSettingValue(AppSettings::CurrentEnvGroup);
}

void EnvelopeSurfaceModel::queueRefresh(bool keepInputColumns) {
    if (!keepInputColumns) {
        m_inputColumns.reset();
    }
    m_pending = true;
    if (m_products) {
        m_products->requestAuthoredRefresh();
    }
}

void EnvelopeSurfaceModel::sessionChanged(unsigned changes) {
    if ((changes & (PresetSession::DocumentChanged | PresetSession::EnvelopeChanged)) != 0) {
        queueRefresh();
    }
}

void EnvelopeSurfaceModel::sourceLayerRefresh(const PresetSession::SourceLayerRefresh& change) {
    if (change.target.group == currentGroup() && m_library.isCurrentLayerTarget(change.target)) {
        queueRefresh(hasPreparedInput(change));
    } else {
        m_inputColumns.reset();
    }
}

void EnvelopeSurfaceModel::vertexDisplayChanged() {
    m_metadata.publishState({ m_metadata.state().active,
            m_settings.getGlobalSettingValue(AppSettings::DrawScales) != 0 });
}

void EnvelopeSurfaceModel::morphChanged(const CycleMorphDocument::Change& change) {
    if (change.quietControl) {
        return;
    }
    if (!m_columns || change.snapshot.primaryAxis != m_columns->primary) {
        queueRefresh();
        return;
    }
    constexpr std::array<int, 4> dimensions {
        Vertex::Time, Vertex::Red, Vertex::Blue, CycleMorphDocument::panDimension
    };
    const int stage = m_settings.getGlobalSettingValue(AppSettings::ViewStage);
    for (size_t index = 0; index < dimensions.size(); ++index) {
        if ((change.touched & (1u << index)) != 0 && CycleMorphDocument::requiresGraphicGridRefresh(
                dimensions[index], change.snapshot.primaryAxis, stage)) {
            queueRefresh();
            return;
        }
    }
}

void EnvelopeSurfaceModel::layerChanged(int group, int index, MeshLibrary::ChangeCause cause, int) {
    if (group != currentGroup() || cause == MeshLibrary::ChangeCause::ScratchRoute) {
        return;
    }
    const bool selectionChanged = !m_columns || m_columns->target.group != group
            || !m_library.isCurrentLayerTarget(m_columns->target);
    if (index == m_library.getCurrentIndex(group) || selectionChanged) {
        queueRefresh();
    }
}

void EnvelopeSurfaceModel::effectiveMeshChanged(int group, Mesh*, MeshLibrary::ChangeCause cause) {
    // E3 reads the durable current mesh, unlike the 2D preview binding.
    if (group == currentGroup() && cause != MeshLibrary::ChangeCause::Preview) {
        queueRefresh();
    }
}

bool EnvelopeSurfaceModel::inputReady() const {
    return m_metadataLifetime && m_products && !m_pending && !m_input.restorationPending()
            && m_metadata.state().active && m_columns
            && (!m_inputColumns || m_inputColumns == m_columns)
            && m_prepared && m_prepared->status == ColumnSurfacePresentation::Status::Ready;
}

std::optional<Rasterization::SnapshotView> EnvelopeSurfaceModel::constructionSnapshot(
        const MeshLibrary::LayerTarget& target, const Mesh* expected) const {
    const auto current = [this, &target, expected] {
        return inputReady() && m_columns->target.group == target.group
                && m_library.isCurrentLayerTarget(m_columns->target)
                && m_library.isCurrentEditableMesh(target, expected);
    };
    if (!current()) {
        return std::nullopt;
    }
    auto snapshot = m_graphics.preparedSnapshot();
    return current() ? std::optional<Rasterization::SnapshotView>(std::move(snapshot)) : std::nullopt;
}

std::shared_ptr<const EnvelopeSurfaceModel::Columns> EnvelopeSurfaceModel::captureColumns(
        int width, int primary, MorphPosition morph, bool detailReduced) {
    auto columns = m_graphics.prepare(width, primary, std::move(morph), detailReduced);
    ++m_preparations;
    if (columns) {
        m_copiedSamples += columns->samples.size();
    }
    return columns;
}

std::shared_ptr<const EnvelopeSurfaceModel::Columns> EnvelopeSurfaceModel::prepareInput(bool restoring) {
    if (!m_metadataLifetime || !m_products) {
        return {};
    }
    const auto morph = m_morph.snapshot();
    auto columns = captureColumns(m_products->preparationWidth(), morph.primaryAxis, morph.position(), restoring);
    if (!columns) {
        m_inputColumns.reset();
        return {};
    }
    m_inputColumns = std::move(columns);
    queueRefresh(true);
    return m_inputColumns;
}

bool EnvelopeSurfaceModel::hasPreparedInput(const PresetSession::SourceLayerRefresh& change) const {
    return change.bindingPrepared && !change.selectedBindingChanged && change.preparedProduct
            && change.preparedProduct == m_inputColumns && change.target.group == currentGroup()
            && m_library.isCurrentLayerTarget(change.target)
            && inputColumnsCurrent(*m_inputColumns, m_morph.snapshot());
}

bool EnvelopeSurfaceModel::inputColumnsCurrent(const Columns& columns,
        const CycleMorphDocument::Snapshot& morph) const {
    if (!m_products || columns.detailReduced || columns.width != m_products->preparationWidth()
            || columns.primary != morph.primaryAxis || columns.target.group != currentGroup()
            || !m_library.isCurrentLayerTarget(columns.target)) {
        return false;
    }
    auto input = morph.position();
    input.resetTime();
    return sameInputMorph(columns.inputMorph, input, columns.primary);
}

void EnvelopeSurfaceModel::prepare(const Round& round) {
    // Authored and canonical completion can consume the same direct input product.
    auto columns = m_inputColumns;
    if (!columns || !inputColumnsCurrent(*columns, round->morph)) {
        m_inputColumns.reset();
        columns = captureColumns(m_products->preparationWidth(), round->morph.primaryAxis,
                                 round->morph.position(), false);
    }
    if (columns == m_columns && m_prepared) {
        return;
    }
    m_prepared.reset();
    m_columns = std::move(columns);
    m_projected.reset();
    if (!m_columns) {
        return;
    }
    std::vector<Column> views;
    views.reserve(m_columns->records.size());
    for (const auto& record : m_columns->records) {
        views.emplace_back(const_cast<float*>(m_columns->samples.data()) + record.offset,
                           record.count, record.x, char(record.midiKey));
    }
    m_prepared.emplace();
    m_builder.prepareRectangle(views, m_palette.getPixels(), EnvelopeSurfacePresentation::surfaceStyle(),
                               *m_prepared);
}

void EnvelopeSurfaceModel::prepareCompleted(const Round& round) {
    if (!m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    const QPointer<EnvelopeSurfaceModel> alive(this);
    const bool restoring = m_input.restorationPending();
    if (!restoring) {
        m_input.clearPendingDetail();
    }
    if (!alive || !m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    bool surfaceChanged = false;
    const bool visible = round->morph.primaryAxis != Vertex::Time;
    // The accepted End intent still owns its queued full-detail completion.
    // Keep owning paint until that source consumes restoration and publishes it.
    if (visible && !restoring && (m_pending || round->morphRefresh || !m_columns
            || m_columns->width != m_products->preparationWidth()
            || m_columns->primary != round->morph.primaryAxis)) {
        prepare(round);
        surfaceChanged = true;
        m_pending = false;
    }
    const bool ready = visible && m_prepared && m_prepared->status == ColumnSurfacePresentation::Status::Ready;
    m_notice = Notice { round, m_metadata.installState({ ready,
            m_settings.getGlobalSettingValue(AppSettings::DrawScales) != 0 }), surfaceChanged };
}

void EnvelopeSurfaceModel::publishCompleted(const Round& round) {
    if (!m_notice || m_notice->round != round || !m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    const auto notice = std::exchange(m_notice, std::nullopt);
    const QPointer<EnvelopeSurfaceModel> alive(this);
    m_metadata.notify(notice->metadata);
    if (!alive || !m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    if (notice->surfaceChanged) {
        Q_EMIT columnsChanged();
    }
    if (alive && m_products && m_products->isCurrentRound(round)) {
        Q_EMIT changed();
    }
}

std::shared_ptr<const ColumnSurfacePresentation::Product> EnvelopeSurfaceModel::projectSurface(
        const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    if (m_metadataLifetime.isNull()) {
        return {};
    }
    if (!m_prepared || m_prepared->status != ColumnSurfacePresentation::Status::Ready) {
        return {};
    }
    if (m_projected && sameBounds(bounds, m_projectedBounds) && zoom == m_projectedZoom) {
        return m_projected;
    }
    auto result = std::make_shared<ColumnSurfacePresentation::Product>();
    m_builder.projectRectangle(*m_prepared, bounds, zoom, *result);
    m_projected = std::move(result);
    m_projectedBounds = bounds;
    m_projectedZoom = zoom;
    ++m_projections;
    return m_projected;
}

QString EnvelopeSurfaceModel::title() {
    return QString::fromUtf8(EnvelopeSurfacePresentation::title());
}

}
