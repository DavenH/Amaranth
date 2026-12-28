#pragma once

#include <memory>
#include <optional>

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <App/VertexDisplayOptions.h>
#include <App/WaveformViewState.h>
#include <UI/Presentation/DetailReductionPresentation.h>
#include <UI/Presentation/ProcessingStagePresentation.h>
#include <UI/Presentation/VertexDisplayPresentation.h>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;

namespace CycleQt {

// Original display preferences share one root View opening and checked publication.
// The engine and Session outlive this control-thread projection.
class ViewDisplayOptionsModel final :
        public QObject
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(QString hoverOnlyText READ hoverOnlyText CONSTANT)
    Q_PROPERTY(bool hoverOnlyChecked READ hoverOnlyChecked NOTIFY displayOptionsChanged)
    Q_PROPERTY(QString scalesText READ scalesText CONSTANT)
    Q_PROPERTY(bool scalesChecked READ scalesChecked NOTIFY displayOptionsChanged)
    Q_PROPERTY(QString pointSizeTitle READ pointSizeTitle CONSTANT)
    Q_PROPERTY(QVariantList pointSizeRows READ pointSizeRows CONSTANT)
    Q_PROPERTY(QVariantMap pointSizeCheckedActions READ pointSizeCheckedActions NOTIFY displayOptionsChanged)
    Q_PROPERTY(int pointSizeScale READ pointSizeScale NOTIFY displayOptionsChanged)
    Q_PROPERTY(QString processingStageTitle READ processingStageTitle CONSTANT)
    Q_PROPERTY(QVariantList processingStageRows READ processingStageRows CONSTANT)
    Q_PROPERTY(int processingStage READ processingStage NOTIFY displayOptionsChanged)
    Q_PROPERTY(QVariantMap processingStageCheckedActions READ processingStageCheckedActions NOTIFY displayOptionsChanged)
    Q_PROPERTY(QVariantMap processingStageEnabledActions READ processingStageEnabledActions NOTIFY displayOptionsChanged)
    Q_PROPERTY(QString reductionTitle READ reductionTitle CONSTANT)
    Q_PROPERTY(QVariantList reductionRows READ reductionRows CONSTANT)
    Q_PROPERTY(int reductionFactor READ reductionFactor NOTIFY displayOptionsChanged)
    Q_PROPERTY(QVariantMap reductionCheckedActions READ reductionCheckedActions NOTIFY displayOptionsChanged)
    Q_PROPERTY(bool openingValid READ openingValid NOTIFY openingValidChanged)

public:
    ViewDisplayOptionsModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~ViewDisplayOptionsModel() override;

    QString hoverOnlyText() const { return QString::fromUtf8(VertexDisplayPresentation::label); }
    bool hoverOnlyChecked() const { return m_hoverOnlyChecked; }
    QString scalesText() const { return QString::fromUtf8(VertexDisplayPresentation::scalesLabel); }
    bool scalesChecked() const { return m_scalesChecked; }
    QString pointSizeTitle() const { return QString::fromUtf8(VertexDisplayPresentation::pointSizeTitle); }
    QVariantList pointSizeRows() const { return m_pointSizeRows; }
    QVariantMap pointSizeCheckedActions() const { return m_pointSizeCheckedActions; }
    int pointSizeScale() const { return m_pointSizeScale; }
    QString processingStageTitle() const { return QString::fromUtf8(ProcessingStagePresentation::title); }
    QVariantList processingStageRows() const { return m_processingStageRows; }
    int processingStage() const { return m_processingStage; }
    QVariantMap processingStageCheckedActions() const { return m_processingStageCheckedActions; }
    QVariantMap processingStageEnabledActions() const { return m_processingStageEnabledActions; }
    QString reductionTitle() const { return QString::fromUtf8(DetailReductionPresentation::title); }
    QVariantList reductionRows() const { return m_reductionRows; }
    int reductionFactor() const { return m_reductionFactor; }
    QVariantMap reductionCheckedActions() const { return m_reductionCheckedActions; }
    bool openingValid() const;

    Q_INVOKABLE void captureOpening();
    Q_INVOKABLE bool toggleHoverOnly();
    Q_INVOKABLE bool toggleScales();
    Q_INVOKABLE bool selectPointSize(int scale);
    Q_INVOKABLE bool selectProcessingStage(int stage);
    Q_INVOKABLE bool selectReductionFactor(int factor);

Q_SIGNALS:
    void displayOptionsChanged();
    void openingValidChanged();

private:
    void refresh();
    bool updateVertexFacts();
    bool updateProcessingFacts();
    bool updateReductionFacts();
    void sessionChanged(unsigned changes) override;
    void vertexDisplayChanged() override;
    void processingStageChanged() override;
    void detailReductionChanged() override;

    const QVariantList m_pointSizeRows;
    const QVariantList m_processingStageRows;
    const QVariantList m_reductionRows;
    VertexDisplayOptions m_options;
    WaveformViewState m_waveformOptions;
    PresetSession& m_session;
    std::optional<CyclePresetFileCommands::Context> m_openingContext;
    bool m_hoverOnlyChecked {};
    bool m_scalesChecked {};
    int m_pointSizeScale {};
    QVariantMap m_pointSizeCheckedActions;
    int m_processingStage {};
    int m_rawDrawWave {};
    QVariantMap m_processingStageCheckedActions;
    QVariantMap m_processingStageEnabledActions;
    int m_reductionFactor {};
    QVariantMap m_reductionCheckedActions;
    bool m_publishedOpeningValid {};
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
