#pragma once

#include <memory>
#include <optional>

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <App/WaveformViewState.h>
#include <UI/Presentation/TimeSurfaceStylePresentation.h>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;

namespace CycleQt {

// The existing Settings and surface pipeline own persistence/preparation. This
// projection translates shared rows and checks one root View opening context.
// The engine and Session outlive this control-thread projection.
class TimeSurfaceColourMenuModel final :
        public QObject
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(QVariantList rows READ rows CONSTANT)
    Q_PROPERTY(QVariantMap checkedActions READ checkedActions NOTIFY checkedActionsChanged)
    Q_PROPERTY(int timeSurfaceStyle READ timeSurfaceStyle NOTIFY checkedActionsChanged)
    Q_PROPERTY(bool openingValid READ openingValid NOTIFY openingValidChanged)

public:
    TimeSurfaceColourMenuModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~TimeSurfaceColourMenuModel() override;

    QString title() const { return QString::fromUtf8(TimeSurfaceStyles::title); }
    QVariantList rows() const { return m_rows; }
    QVariantMap checkedActions() const { return m_checkedActions; }
    int timeSurfaceStyle() const { return m_style; }
    bool openingValid() const;

    Q_INVOKABLE void captureOpening();
    Q_INVOKABLE bool trigger(int style);

Q_SIGNALS:
    void checkedActionsChanged();
    void openingValidChanged();

private:
    void refresh();
    void sessionChanged(unsigned changes) override;

    const QVariantList m_rows;
    WaveformViewState m_view;
    PresetSession& m_session;
    std::optional<CyclePresetFileCommands::Context> m_openingContext;
    int m_style {};
    QVariantMap m_checkedActions;
    bool m_publishedOpeningValid {};
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
