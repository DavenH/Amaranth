#pragma once

#include <memory>
#include <optional>

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <App/CycleAudioOptions.h>
#include <UI/Presentation/AudioMenuPresentation.h>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;

namespace CycleQt {

// Settings owns the options. This control-thread projection captures one file
// context per root popup; Session retains dirty publication and preset lifetime.
// The engine and Session outlive this projection.
class AudioMenuModel final :
        public QObject
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(QVariantList rows READ rows CONSTANT)
    Q_PROPERTY(QVariantList rangeRows READ rangeRows CONSTANT)
    Q_PROPERTY(QVariantMap checkedActions READ checkedActions NOTIFY checkedActionsChanged)
    Q_PROPERTY(bool declick READ declick NOTIFY checkedActionsChanged)
    Q_PROPERTY(int pitchBendRange READ pitchBendRange NOTIFY checkedActionsChanged)
    Q_PROPERTY(bool openingValid READ openingValid NOTIFY openingValidChanged)

public:
    AudioMenuModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~AudioMenuModel() override;

    QString title() const { return QString::fromUtf8(AudioMenuPresentation::title); }
    QVariantList rows() const { return m_rows; }
    QVariantList rangeRows() const { return m_rangeRows; }
    QVariantMap checkedActions() const { return m_checkedActions; }
    bool declick() const;
    int pitchBendRange() const { return m_facts.pitchBendRange; }
    bool openingValid() const;

    Q_INVOKABLE void captureOpening();
    Q_INVOKABLE bool trigger(int value);

Q_SIGNALS:
    void checkedActionsChanged();
    void openingValidChanged();
    void modulationRequested();

private:
    void refresh();
    void sessionChanged(unsigned changes) override;

    const QVariantList m_rows;
    const QVariantList m_rangeRows;
    CycleAudioOptions m_options;
    PresetSession& m_session;
    std::optional<CyclePresetFileCommands::Context> m_openingContext;
    CycleAudioOptions::Facts m_facts {};
    QVariantMap m_checkedActions;
    bool m_publishedOpeningValid {};
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
