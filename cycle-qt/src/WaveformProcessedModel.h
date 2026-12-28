#pragma once

#include <memory>
#include <optional>
#include <vector>

#include <QPointer>

#include <App/GraphicProductsSource.h>
#include <App/WaveformViewState.h>

#include "GraphicCompletion.h"
#include "WaveformProcessedSource.h"
#include "domain/PresetSession.h"

class CycleEngineBootstrap;
class CycleMorphDocument;
class MeshLibrary;
class Settings;

namespace CycleQt {

class GraphicProductsModel;

// Installs each completed Source round through owning columns. Only selected
// cross-sections enter the original shared current/history preparation recipes.
class WaveformProcessedModel final :
        public WaveformProcessedSource
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(bool waterfall READ waterfall NOTIFY changed)

public:
    WaveformProcessedModel(CycleEngineBootstrap& engine, PresetSession& session,
                           GraphicProductsModel& products, QObject* parent = nullptr);
    ~WaveformProcessedModel() override;

    std::shared_ptr<const WaveformProcessedPresentation::Prepared> preparedWaveform() const override { return m_prepared; }
    std::shared_ptr<const WaveformWaterfallPresentation::Prepared> preparedWaterfall() const override;
    WaveformProcessedPresentation::State presentationState() const override { return m_state; }
    bool waterfall() const;
    Q_INVOKABLE void setWaterfall(bool waterfall);

Q_SIGNALS:
    void changed();

private:
    using Round = GraphicCompletion::Round;

    struct CompletionNotice {
        Round round;
    };

    void sessionChanged(unsigned changes) override;
    void queueRefresh();
    void refresh();
    void prepareCompleted(const Round& round);
    void publishCompleted(const Round& round);
    void install(const Round& round);
    void publish(std::shared_ptr<const CompletionNotice> notice);
    WaveformProcessedPresentation::State readState(
            const std::shared_ptr<const GraphicProductsSource::TimeColumns>& columns) const;
    bool prepare(std::shared_ptr<const GraphicProductsSource::TimeColumns> columns,
                 const WaveformProcessedPresentation::Selection& selection);
    bool prepareWaterfall(std::shared_ptr<const GraphicProductsSource::TimeColumns> columns,
                          std::optional<float> progress, float depth);
    void cacheWaterfallColumns(std::shared_ptr<const GraphicProductsSource::TimeColumns> columns);

    bool m_pending {};
    bool m_refreshQueued {};
    bool m_waveformPending {};
    bool m_changedPending {};
    qulonglong m_publicationPulls {};
    qulonglong m_numericPreparations {};
    qulonglong m_selectedColumnViews {};
    qulonglong m_waterfallPreparations {};
    qulonglong m_waterfallColumnViews {};
    std::optional<float> m_waterfallProgress;
    float m_waterfallDepth {};
    WaveformProcessedPresentation::State m_state;
    WaveformProcessedPresentation::Selection m_selection;
    WaveformProcessedPresentation::Builder m_builder;
    WaveformWaterfallPresentation::Builder m_waterfallBuilder;
    std::shared_ptr<const GraphicProductsSource::TimeColumns> m_columns;
    std::shared_ptr<const WaveformProcessedPresentation::Prepared> m_prepared;
    std::shared_ptr<const GraphicProductsSource::TimeColumns> m_waterfallColumns;
    std::vector<Column> m_waterfallViews;
    std::shared_ptr<const WaveformWaterfallPresentation::Prepared> m_waterfall;
    std::shared_ptr<const CompletionNotice> m_notice;
    QPointer<GraphicProductsModel> m_products;
    MeshLibrary& m_library;
    Settings& m_settings;
    CycleMorphDocument& m_morph;
    WaveformViewState m_viewState;
    std::unique_ptr<PresetSession::Subscription> m_sessionSubscription;
    std::unique_ptr<GraphicCompletion::Subscription> m_completionSubscription;
};

}
