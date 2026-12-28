#include <utility>

#include <QMetaObject>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/WaveformSurfacePresentation.h>
#include <Util/CycleEnums.h>

#include "GraphicProductsModel.h"
#include "WaveformProcessedModel.h"

namespace CycleQt {
namespace {
    Buffer<float> columnView(const GraphicProductsSource::TimeColumns& columns, int index) {
        if (!juce::isPositiveAndBelow(index, columns.records.size())) {
            return {};
        }
        const auto& record = columns.records[std::size_t(index)];
        if (record.count < 2 || record.offset > columns.samples.size()
                || std::size_t(record.count) > columns.samples.size() - record.offset) {
            return {};
        }
        // The shared original recipe reads aliases while the owning DTO stays retained.
        return { const_cast<float*>(columns.samples.data() + record.offset), record.count };
    }
}

WaveformProcessedModel::WaveformProcessedModel(CycleEngineBootstrap& engine, PresetSession& session,
                                             GraphicProductsModel& products, QObject* parent) :
        WaveformProcessedSource (parent)
    ,   m_waterfallBuilder      (m_builder)
    ,   m_products              (&products)
    ,   m_library               (engine.repository().get<MeshLibrary>("MeshLibrary"))
    ,   m_settings              (engine.repository().get<Settings>("Settings"))
    ,   m_morph                 (engine.morphDocument())
    ,   m_viewState             (engine.repository()) {
    setObjectName(QStringLiteral("waveformProcessedModel"));
    m_completionSubscription = products.subscribeAuthored(*this,
            [this](const Round& round) { prepareCompleted(round); },
            [this](const Round& round) { publishCompleted(round); });
    connect(&products, &QObject::destroyed, this, [this] {
        m_completionSubscription.reset();
        m_notice.reset();
        m_products = nullptr;
        queueRefresh();
    });
    m_sessionSubscription = session.subscribe(*this);
    queueRefresh();
}

WaveformProcessedModel::~WaveformProcessedModel() {
    m_completionSubscription.reset();
    m_sessionSubscription.reset();
}

bool WaveformProcessedModel::waterfall() const {
    return m_viewState.waterfallEnabled();
}

void WaveformProcessedModel::setWaterfall(bool waterfall) {
    if (m_viewState.setWaterfall(waterfall)) {
        queueRefresh();
    }
}

void WaveformProcessedModel::sessionChanged(unsigned changes) {
    if ((changes & (PresetSession::DocumentChanged | PresetSession::StateChanged)) != 0) {
        queueRefresh();
    }
}

void WaveformProcessedModel::queueRefresh() {
    m_pending = true;
    if (m_refreshQueued) {
        return;
    }
    m_refreshQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        if (m_pending) {
            refresh();
        }
    }, Qt::QueuedConnection);
}

WaveformProcessedPresentation::State WaveformProcessedModel::readState(
        const std::shared_ptr<const GraphicProductsSource::TimeColumns>& columns) const {
    WaveformProcessedPresentation::State state;
    state.drawWave = m_settings.getGlobalSetting(AppSettings::DrawWave) != 0;
    state.waterfall = waterfall();
    if (m_products == nullptr) {
        return state;
    }
    state.viewStage = columns != nullptr ? columns->stage : m_settings.getGlobalSetting(AppSettings::ViewStage);
    state.columnCount = columns != nullptr ? columns->records.size() : 0;
    state.drawGrid = WaveformSurfacePresentation::shouldDrawGrid(state.viewStage, m_products->activeTimeLayers());
    const auto* properties = m_library.getCurrentProps(LayerGroups::GroupTime);
    state.meshEnabled = properties != nullptr && properties->active;
    return state;
}

void WaveformProcessedModel::refresh() {
    const auto round = m_products ? m_products->completedPublication() : Round {};
    if (m_products && (!round || !m_products->isCurrentRound(round))) {
        // The coordinator exposes only fully prepared owning rounds.
        // Source completion never waits for global idle.
        m_products->requestAuthoredRefresh();
        return;
    }
    m_pending = false;
    install(round);
    publish(m_notice);
}

void WaveformProcessedModel::prepareCompleted(const Round& round) {
    if (!m_products || !m_products->isCurrentRound(round)) {
        return;
    }
    m_pending = false;
    install(round);
}

void WaveformProcessedModel::publishCompleted(const Round& round) {
    if (m_notice && m_notice->round == round && m_products && m_products->isCurrentRound(round)) {
        publish(m_notice);
    }
}

void WaveformProcessedModel::install(const Round& round) {
    ++m_publicationPulls;
    const auto columns = round ? round->timeColumns : nullptr;
    const auto progress = round ? round->displayProgress : std::optional<float> {};
    const auto state = readState(columns);
    const bool visible = progress && WaveformProcessedPresentation::shouldDrawOutline(state);
    const auto selection = visible ? WaveformProcessedPresentation::select(*progress, state.columnCount)
            : WaveformProcessedPresentation::Selection {};
    const bool numericChanged = prepare(visible ? columns : nullptr, selection);
    const bool historyChanged = state.waterfall || columns == nullptr || !progress
            ? prepareWaterfall(progress ? columns : nullptr, progress, m_morph.getPrimaryViewDepth()) : false;
    const bool stateChanged = !(state == m_state);
    m_state = state;
    m_waveformPending |= numericChanged || historyChanged || stateChanged;
    m_changedPending |= numericChanged || historyChanged || stateChanged;
    m_notice = std::make_shared<const CompletionNotice>(CompletionNotice { round });
}

void WaveformProcessedModel::publish(std::shared_ptr<const CompletionNotice> notice) {
    const QPointer<WaveformProcessedModel> alive(this);
    const auto current = [&] {
        return alive && m_notice == notice
                && (!notice->round || (m_products && m_products->isCurrentRound(notice->round)));
    };
    if (!current()) {
        return;
    }
    if (std::exchange(m_waveformPending, false)) {
        Q_EMIT waveformChanged();
    }
    if (current() && std::exchange(m_changedPending, false)) {
        Q_EMIT changed();
    }
}

bool WaveformProcessedModel::prepare(std::shared_ptr<const GraphicProductsSource::TimeColumns> columns,
                                     const WaveformProcessedPresentation::Selection& selection) {
    if (m_columns == columns && m_selection.first == selection.first && m_selection.second == selection.second
            && m_selection.portion == selection.portion) {
        return false;
    }
    m_columns = std::move(columns);
    m_selection = selection;
    m_prepared.reset();
    if (m_columns != nullptr) {
        const auto first = columnView(*m_columns, selection.first);
        const auto second = columnView(*m_columns, selection.second);
        m_selectedColumnViews += 2;
        ++m_numericPreparations;
        auto prepared = std::make_shared<WaveformProcessedPresentation::Prepared>(
                m_builder.prepare(first, second, selection.portion));
        if (prepared->x.size() >= 2) {
            m_prepared = std::move(prepared);
        }
    }
    return true;
}

std::shared_ptr<const WaveformWaterfallPresentation::Prepared> WaveformProcessedModel::preparedWaterfall() const {
    return m_state.waterfall ? m_waterfall : nullptr;
}

void WaveformProcessedModel::cacheWaterfallColumns(
        std::shared_ptr<const GraphicProductsSource::TimeColumns> columns) {
    // Retire aliases before their owner. New views retain packed samples unchanged.
    m_waterfallViews.clear();
    m_waterfallColumns = std::move(columns);
    if (m_waterfallColumns == nullptr) {
        return;
    }
    m_waterfallViews.reserve(m_waterfallColumns->records.size());
    for (std::size_t index = 0; index < m_waterfallColumns->records.size(); ++index) {
        const auto& record = m_waterfallColumns->records[index];
        const auto view = columnView(*m_waterfallColumns, int(index));
        m_waterfallViews.emplace_back(view.get(), view.size(), record.x, char(record.midiKey));
    }
    m_waterfallColumnViews += m_waterfallViews.size();
}

bool WaveformProcessedModel::prepareWaterfall(
        std::shared_ptr<const GraphicProductsSource::TimeColumns> columns, std::optional<float> progress, float depth) {
    if (m_waterfallColumns == columns && m_waterfallProgress == progress && m_waterfallDepth == depth) {
        return false;
    }
    if (m_waterfallColumns != columns) {
        cacheWaterfallColumns(std::move(columns));
    }
    m_waterfallProgress = progress;
    m_waterfallDepth = depth;
    m_waterfall.reset();
    if (m_waterfallColumns != nullptr && progress) {
        ++m_waterfallPreparations;
        m_waterfall = std::make_shared<const WaveformWaterfallPresentation::Prepared>(
                m_waterfallBuilder.prepare(m_waterfallViews, *progress, depth));
    }
    return true;
}

}
