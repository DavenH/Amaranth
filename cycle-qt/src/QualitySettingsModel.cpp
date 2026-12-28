#include <utility>

#include <QPointer>
#include <QStringList>
#include <QRect>

#include <App/CycleEngineBootstrap.h>
#include <UI/Presentation/QualitySettingsPresentation.h>
#include <UI/Presentation/SettingsPresentation.h>

#include "QualitySettingsModel.h"

namespace CycleQt {
namespace {

QVariantList originalControls() {
    static constexpr std::array<const char*, 5> names {
        "qualityRealtimeOversampling", "qualityRenderOversampling", "qualityControlRate",
        "qualityRealtimeResampling", "qualityRenderResampling"
    };
    const auto frame = QualitySettingsPresentation::layout({ 0, 0,
            SettingsPresentation::preferredWidth - 2,
            SettingsPresentation::preferredHeight - SettingsPresentation::tabDepth - 1 });
    QVariantList result;
    for (const auto control : CycleQualityOptions::controls) {
        QVariantList choices;
        for (const auto& choice : CycleQualityOptions::choices(control)) {
            if (choice.visible) {
                const auto bounds = frame.controls[static_cast<std::size_t>(control)];
                const auto size = QualitySettingsPresentation::popupChoiceSize(
                        choice.label, bounds.getWidth(), bounds.getHeight());
                choices.append(QVariantMap { { "item", choice.item }, { "text", QString::fromUtf8(choice.label) },
                        { "width", size.x }, { "height", size.y } });
            }
        }
        result.append(QVariantMap { { "control", static_cast<int>(control) },
                { "name", QString::fromUtf8(names[static_cast<std::size_t>(control)]) }, { "choices", choices } });
    }
    return result;
}

QRect rect(const juce::Rectangle<int>& bounds) {
    return { bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight() };
}

}

QualitySettingsModel::QualitySettingsModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QObject        (parent)
    ,   m_options      (engine.repository())
    ,   m_session      (session)
    ,   m_controls     (originalControls())
    ,   m_subscription (session.subscribe(*this)) {
    refresh();
}

QualitySettingsModel::~QualitySettingsModel() = default;

QSize QualitySettingsModel::preferredSize() {
    return { SettingsPresentation::preferredWidth, SettingsPresentation::preferredHeight };
}

QVariantMap QualitySettingsModel::captions() {
    namespace Presentation = QualitySettingsPresentation;
    return { { "title", QString::fromUtf8(SettingsPresentation::title) },
             { "tab", QString::fromUtf8(Presentation::tabLabel) },
             { "audio", QString::fromUtf8(Presentation::audioTitle) },
             { "modulation", QString::fromUtf8(Presentation::modulationTitle) },
             { "realtime", QString::fromUtf8(Presentation::realtimeLabel) },
             { "render", QString::fromUtf8(Presentation::renderLabel) },
             { "labels", QStringList { QString::fromUtf8(Presentation::oversamplingLabel),
                     QString::fromUtf8(Presentation::resamplingLabel), QString::fromUtf8(Presentation::controlRateLabel),
                     QString::fromUtf8(Presentation::smoothingLabel) } } };
}

QVariantMap QualitySettingsModel::layout(int width, int height) {
    const auto frame = QualitySettingsPresentation::layout({ 0, 0, width, height });
    QVariantList labels;
    QVariantList controls;
    for (const auto& bounds : frame.labels) {
        labels.append(rect(bounds));
    }
    for (const auto& bounds : frame.controls) {
        controls.append(rect(bounds));
    }
    return { { "audio", rect(frame.audioTitle) }, { "modulation", rect(frame.modulationTitle) },
             { "realtime", rect(frame.realtimeTitle) }, { "render", rect(frame.renderTitle) },
             { "labels", labels }, { "controls", controls }, { "smoothing", rect(frame.smoothing) },
             { "smoothingTick", QRectF(frame.smoothingTick.getX(), frame.smoothingTick.getY(),
                     frame.smoothingTick.getWidth(), frame.smoothingTick.getHeight()) },
             { "popupBorder", QualitySettingsPresentation::popupBorder } };
}

void QualitySettingsModel::refresh() {
    const auto facts = m_options.facts();
    if (facts == m_facts && !m_selectedItems.isEmpty()) {
        return;
    }
    m_facts = facts;
    QVariantMap selected;
    for (const auto control : CycleQualityOptions::controls) {
        selected.insert(QString::number(static_cast<int>(control)), m_options.selectedItem(control));
    }
    m_selectedItems = std::move(selected);
    Q_EMIT changed();
}

QString QualitySettingsModel::captureChoice() {
    const auto token = QString::number(++m_serial);
    m_opening = Opening { token, m_session.captureFileContext() };
    return token;
}

void QualitySettingsModel::retireChoice(const QString& token) {
    if (m_opening && m_opening->token == token) {
        m_opening.reset();
    }
}

void QualitySettingsModel::retireChoices() {
    m_opening.reset();
    Q_EMIT choiceInvalidated();
}

bool QualitySettingsModel::accepts(const QString& token) const {
    return m_opening && m_opening->token == token && m_session.isCurrentFileContext(m_opening->context);
}

bool QualitySettingsModel::finish(const CycleQualityOptions::Result& result) {
    const QPointer<QualitySettingsModel> alive(this);
    if (result.markModified) {
        m_session.markModified();
    }
    if (alive) {
        refresh();
    }
    return result.accepted;
}

bool QualitySettingsModel::choose(const QString& token, int item) {
    if (!accepts(token)) {
        return false;
    }
    m_opening.reset();
    return finish(m_options.choose(item));
}

bool QualitySettingsModel::toggleSmoothing(const QString& token) {
    if (!accepts(token)) {
        return false;
    }
    m_opening.reset();
    return finish(m_options.toggleSmoothing());
}

void QualitySettingsModel::sessionChanged(unsigned) {
    const QPointer<QualitySettingsModel> alive(this);
    if (m_opening && !m_session.isCurrentFileContext(m_opening->context)) {
        retireChoices();
    }
    if (alive) {
        refresh();
    }
}

}
