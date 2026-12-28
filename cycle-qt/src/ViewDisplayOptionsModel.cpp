#include <utility>

#include <QPointer>

#include <App/CycleEngineBootstrap.h>

#include "ViewDisplayOptionsModel.h"

namespace CycleQt {
namespace {

QVariantList originalPointSizeRows() {
    QVariantList result;
    for (const auto& entry : VertexDisplayPresentation::pointSizeEntries) {
        result.append(QVariantMap { { "scale", entry.scale }, { "text", QString::fromUtf8(entry.label) },
                { "objectName", QStringLiteral("vertexPointSize%1xAction").arg(entry.scale) } });
    }
    return result;
}

QVariantList originalProcessingStageRows() {
    QVariantList result;
    for (const auto& entry : ProcessingStagePresentation::entries) {
        result.append(QVariantMap { { "stage", entry.stage }, { "text", QString::fromUtf8(entry.label) },
                { "objectName", QStringLiteral("processingStage%1Action").arg(entry.stage) } });
    }
    return result;
}

QVariantList originalReductionRows() {
    QVariantList result;
    for (const auto& entry : DetailReductionPresentation::entries) {
        result.append(QVariantMap { { "factor", entry.factor }, { "text", QString::fromUtf8(entry.label) },
                { "objectName", QStringLiteral("detailReduction%1xAction").arg(entry.factor) } });
    }
    return result;
}

}

ViewDisplayOptionsModel::ViewDisplayOptionsModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QObject               (parent)
    ,   m_pointSizeRows       (originalPointSizeRows())
    ,   m_processingStageRows (originalProcessingStageRows())
    ,   m_reductionRows       (originalReductionRows())
    ,   m_options             (engine.repository())
    ,   m_waveformOptions     (engine.repository())
    ,   m_session             (session)
    ,   m_subscription        (session.subscribe(*this)) {
    refresh();
}

ViewDisplayOptionsModel::~ViewDisplayOptionsModel() = default;

bool ViewDisplayOptionsModel::openingValid() const {
    return m_openingContext && m_session.isCurrentFileContext(*m_openingContext);
}

void ViewDisplayOptionsModel::captureOpening() {
    m_openingContext = m_session.captureFileContext();
    refresh();
}

void ViewDisplayOptionsModel::refresh() {
    const bool vertexChanged = updateVertexFacts();
    const bool stageChanged = updateProcessingFacts();
    const bool reductionChanged = updateReductionFacts();
    const bool valid = openingValid();
    const bool validityChanged = std::exchange(m_publishedOpeningValid, valid) != valid;
    const QPointer<ViewDisplayOptionsModel> alive(this);
    if (vertexChanged || stageChanged || reductionChanged) {
        Q_EMIT displayOptionsChanged();
    }
    if (alive && validityChanged) {
        Q_EMIT openingValidChanged();
    }
}

bool ViewDisplayOptionsModel::updateVertexFacts() {
    const bool hover = m_options.checked();
    const bool scales = m_options.scalesChecked();
    const int size = m_options.rawPointSize();
    const bool sizeChanged = size != m_pointSizeScale || m_pointSizeCheckedActions.isEmpty();
    const bool optionsChanged = hover != m_hoverOnlyChecked || scales != m_scalesChecked || sizeChanged;
    m_hoverOnlyChecked = hover;
    m_scalesChecked = scales;
    if (sizeChanged) {
        m_pointSizeScale = size;
        QVariantMap checked;
        for (const auto& entry : VertexDisplayPresentation::pointSizeEntries) {
            checked.insert(QString::number(entry.scale), entry.scale == size);
        }
        m_pointSizeCheckedActions = std::move(checked);
    }
    return optionsChanged;
}

bool ViewDisplayOptionsModel::updateProcessingFacts() {
    const int stage = m_waveformOptions.processingStage();
    const int drawWave = m_waveformOptions.rawDrawWave();
    if (stage == m_processingStage && drawWave == m_rawDrawWave && !m_processingStageCheckedActions.isEmpty()) {
        return false;
    }
    m_processingStage = stage;
    m_rawDrawWave = drawWave;
    QVariantMap checked;
    QVariantMap enabled;
    for (const auto& entry : ProcessingStagePresentation::entries) {
        const auto key = QString::number(entry.stage);
        checked.insert(key, entry.stage == stage);
        enabled.insert(key, ProcessingStagePresentation::enabled(entry.stage, drawWave));
    }
    m_processingStageCheckedActions = std::move(checked);
    m_processingStageEnabledActions = std::move(enabled);
    return true;
}

bool ViewDisplayOptionsModel::updateReductionFacts() {
    const int factor = m_waveformOptions.detailReductionFactor();
    if (factor == m_reductionFactor && !m_reductionCheckedActions.isEmpty()) {
        return false;
    }
    m_reductionFactor = factor;
    QVariantMap checked;
    for (const auto& entry : DetailReductionPresentation::entries) {
        checked.insert(QString::number(entry.factor), entry.factor == factor);
    }
    m_reductionCheckedActions = std::move(checked);
    return true;
}

void ViewDisplayOptionsModel::sessionChanged(unsigned) { refresh(); }

void ViewDisplayOptionsModel::vertexDisplayChanged() { refresh(); }

void ViewDisplayOptionsModel::processingStageChanged() { refresh(); }

void ViewDisplayOptionsModel::detailReductionChanged() { refresh(); }

bool ViewDisplayOptionsModel::toggleHoverOnly() {
    if (!openingValid() || !m_options.toggleHoverOnly()) {
        return false;
    }
    m_session.vertexDisplayChanged();
    return true;
}

bool ViewDisplayOptionsModel::toggleScales() {
    if (!openingValid() || !m_options.toggleScales()) {
        return false;
    }
    m_session.vertexDisplayChanged();
    return true;
}

bool ViewDisplayOptionsModel::selectPointSize(int scale) {
    if (!openingValid()) {
        return false;
    }
    const auto selection = m_options.selectPointSize(scale);
    if (!selection.accepted) {
        return false;
    }
    if (selection.changed) {
        m_session.vertexDisplayChanged();
    }
    // Display delivery may destroy this projection or replace its document.
    return true;
}

bool ViewDisplayOptionsModel::selectProcessingStage(int stage) {
    if (!openingValid() || !ProcessingStagePresentation::enabled(stage, m_waveformOptions.rawDrawWave())) {
        return false;
    }
    const auto selection = m_waveformOptions.selectProcessingStage(stage);
    if (!selection.accepted) {
        return false;
    }
    if (selection.changed) {
        m_session.processingStageChanged();
    }
    return true;
}

bool ViewDisplayOptionsModel::selectReductionFactor(int factor) {
    if (!openingValid()) {
        return false;
    }
    const auto selection = m_waveformOptions.selectDetailReduction(factor);
    if (!selection.accepted) {
        return false;
    }
    if (selection.changed) {
        m_session.detailReductionChanged();
    }
    return true;
}

}
