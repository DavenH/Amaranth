#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

#include <QObject>
#include <QString>
#include <QVariantMap>

#include <App/CycleAudioDeviceOptions.h>

class CycleEngineBootstrap;

namespace CycleQt {

// Toolkit snapshots and page-choice admission. The shared device boundary owns
// actual manager commands; playback remains with the existing output owner.
class AudioSettingsModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)
    Q_PROPERTY(QVariantMap captions READ captions CONSTANT)

public:
    explicit AudioSettingsModel(CycleEngineBootstrap& engine, QObject* parent = nullptr);
    ~AudioSettingsModel() override;

    QVariantMap state() const { return m_snapshot; }
    static QVariantMap captions();
    void observeManager();
    Q_INVOKABLE void setActive(bool active);
    Q_INVOKABLE void retire();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE QString captureChoice();
    Q_INVOKABLE void retireChoice(const QString& token);
    Q_INVOKABLE void retireChoices();
    Q_INVOKABLE bool chooseType(const QString& token, const QString& name);
    Q_INVOKABLE bool chooseOutput(const QString& token, const QString& name);
    Q_INVOKABLE bool chooseRate(const QString& token, int value);
    Q_INVOKABLE bool chooseBuffer(const QString& token, int value);
    Q_INVOKABLE bool toggleOutput(const QString& token, int row);
    Q_INVOKABLE bool toggleMidi(const QString& token, const QString& identifier);
    Q_INVOKABLE bool test(const QString& token);
    Q_INVOKABLE bool controlPanel(const QString& token);
    Q_INVOKABLE bool reset(const QString& token);
    Q_INVOKABLE bool bluetooth(const QString& token);

Q_SIGNALS:
    void changed();
    void choiceInvalidated();
    void commandFailed(const QString& error);

private:
    using State = CycleAudioDeviceOptions::State;
    using Current = CycleAudioDeviceOptions::Current;
    using Operation = std::function<CycleAudioDeviceOptions::Result(const State&, Current)>;
    struct Opening {
        QString token;
        std::shared_ptr<const State> state;
    };

    void queueRefresh(const juce::String& error);
    bool accepts(const QString& token) const;
    Current current(const QString& token);
    bool perform(const QString& token, const Operation& operation, bool projectionMatches = false);

    CycleAudioDeviceOptions m_options;
    std::shared_ptr<const State> m_state;
    QVariantMap m_snapshot;
    std::optional<Opening> m_opening;
    std::uint64_t m_serial {};
    QString m_pendingError;
    bool m_active {};
    bool m_retired {};
    bool m_refreshQueued {};
};

}
