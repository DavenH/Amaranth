#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include <QObject>
#include <QSize>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <App/CycleQualityOptions.h>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;

namespace CycleQt {

// Control-thread projection only. The shared owner retains quality decisions;
// each pending control activation captures the existing preset file context.
class QualitySettingsModel final :
        public QObject
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(QSize preferredSize READ preferredSize CONSTANT)
    Q_PROPERTY(QVariantList controls READ controls CONSTANT)
    Q_PROPERTY(QVariantMap captions READ captions CONSTANT)
    Q_PROPERTY(QVariantMap selectedItems READ selectedItems NOTIFY changed)
    Q_PROPERTY(bool smoothing READ smoothing NOTIFY changed)

public:
    QualitySettingsModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~QualitySettingsModel() override;

    static QSize preferredSize();
    QVariantList controls() const { return m_controls; }
    static QVariantMap captions();
    QVariantMap selectedItems() const { return m_selectedItems; }
    bool smoothing() const { return m_facts.smoothing == 1; }
    Q_INVOKABLE static QVariantMap layout(int width, int height);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE QString captureChoice();
    Q_INVOKABLE void retireChoice(const QString& token);
    Q_INVOKABLE void retireChoices();
    Q_INVOKABLE bool choose(const QString& token, int item);
    Q_INVOKABLE bool toggleSmoothing(const QString& token);

Q_SIGNALS:
    void changed();
    void choiceInvalidated();

private:
    struct Opening {
        QString token;
        CyclePresetFileCommands::Context context;
    };

    bool accepts(const QString& token) const;
    bool finish(const CycleQualityOptions::Result& result);
    void sessionChanged(unsigned changes) override;

    CycleQualityOptions m_options;
    PresetSession& m_session;
    const QVariantList m_controls;
    CycleQualityOptions::Facts m_facts {};
    QVariantMap m_selectedItems;
    std::optional<Opening> m_opening;
    std::uint64_t m_serial {};
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
