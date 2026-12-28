#include <algorithm>
#include <utility>

#include <QPointer>
#include <QVariantList>

#include <App/CycleEngineBootstrap.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>
#include <UI/Presentation/ComboBoxPresentation.h>
#include <UI/Presentation/PopupMenuPresentation.h>

#include "AudioSettingsModel.h"

namespace CycleQt {
namespace {

QString text(const juce::String& value) { return QString::fromUtf8(value.toRawUTF8()); }

juce::String original(const QString& value) {
    const auto utf8 = value.toUtf8();
    return juce::String::fromUTF8(utf8.constData(), int(utf8.size()));
}

QVariantMap choice(const QVariant& item, const juce::String& label) {
    const auto frame = ComboBoxPresentation::frame(100, 24, {});
    const auto size = PopupMenuPresentation::idealSize(
            label, false, frame.textBounds.getHeight(), juce::Font { juce::FontOptions(17.f) });
    return { { "item", item }, { "text", text(label) }, { "width", size.x }, { "height", size.y } };
}

QVariantList choices(const juce::StringArray& values) {
    QVariantList result;
    for (const auto& value : values) {
        result.append(choice(text(value), value));
    }
    return result;
}

QVariantList choices(const std::vector<CycleAudioDeviceOptions::NumericChoice>& values) {
    QVariantList result;
    for (const auto& value : values) {
        result.append(choice(value.value, value.text));
    }
    return result;
}

QVariantList toggles(const std::vector<CycleAudioDeviceOptions::ToggleRow>& values) {
    QVariantList result;
    for (const auto& value : values) {
        result.append(QVariantMap { { "item", text(value.identifier) }, { "text", text(value.text) },
                                    { "checked", value.enabled } });
    }
    return result;
}

bool contains(const std::vector<CycleAudioDeviceOptions::NumericChoice>& values, int value) {
    return std::any_of(values.begin(), values.end(), [value](const auto& row) { return row.value == value; });
}

QVariantMap project(const CycleAudioDeviceOptions::State& state) {
    auto output = choices(state.outputs);
    output.append(choice(QString(), "<< none >>"));
    return {
        { "types", choices(state.types) }, { "outputs", output }, { "rates", choices(state.rates) },
        { "buffers", choices(state.buffers) }, { "channels", toggles(state.channels) }, { "midi", toggles(state.midi) },
        { "type", text(state.context.type) },
        { "output", state.outputs.contains(state.context.output) ? text(state.context.output) : QString() },
        { "rate", state.selectedRate }, { "rateText", QString::number(state.selectedRate) + QStringLiteral(" Hz") },
        { "buffer", state.selectedBuffer }, { "backendAvailable", state.backendAvailable },
        { "separateOutputs", state.separateOutputs },
        { "currentDevice", state.currentDevice }, { "testAvailable", state.testAvailable },
        { "controlPanel", state.controlPanel }, { "bluetooth", state.bluetooth },
        { "outputRunning", state.outputRunning }
    };
}

}

AudioSettingsModel::AudioSettingsModel(CycleEngineBootstrap& engine, QObject* parent) :
        QObject   (parent)
    ,   m_options (engine.repository().get<AudioHub>("AudioHub"), engine.audioPlayback(),
            [this](const juce::String& error) { queueRefresh(error); }) {
    m_snapshot = project({});
}

AudioSettingsModel::~AudioSettingsModel() = default;

void AudioSettingsModel::observeManager() {
    if (!m_retired) {
        m_options.observe();
    }
}

QVariantMap AudioSettingsModel::captions() {
    return { { "tab", QStringLiteral("Audio") }, { "type", QStringLiteral("Audio device type:") },
             { "output", QStringLiteral("Output:") }, { "device", QStringLiteral("Device:") },
             { "channels", QStringLiteral("Active output channels:") },
             { "rate", QStringLiteral("Sample rate:") }, { "buffer", QStringLiteral("Audio buffer size:") },
             { "midi", QStringLiteral("Active MIDI inputs:") },
             { "noMidi", QStringLiteral("(No MIDI inputs available)") },
             { "error", QStringLiteral("Error when trying to open audio device!") } };
}

void AudioSettingsModel::refresh() {
    if (m_retired) {
        return;
    }
    auto state = m_options.state();
    auto snapshot = project(state);
    m_state = std::make_shared<const State>(std::move(state));
    if (snapshot == m_snapshot) {
        return;
    }
    m_snapshot = std::move(snapshot);
    const QPointer<AudioSettingsModel> alive(this);
    retireChoices();
    if (alive) {
        Q_EMIT changed();
    }
}

void AudioSettingsModel::queueRefresh(const juce::String& error) {
    if (m_retired) {
        return;
    }
    if (error.isNotEmpty()) {
        m_pendingError = text(error);
    }
    if (!m_active || m_refreshQueued) {
        return;
    }
    m_refreshQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_refreshQueued = false;
        if (!m_active || m_retired) {
            return;
        }
        const auto error = std::exchange(m_pendingError, {});
        const QPointer<AudioSettingsModel> alive(this);
        refresh();
        if (alive && m_active && !m_retired && !error.isEmpty()) {
            Q_EMIT commandFailed(error);
        }
    }, Qt::QueuedConnection);
}

void AudioSettingsModel::setActive(bool active) {
    if (m_retired || m_active == active) {
        return;
    }
    m_active = active;
    const auto activation = m_serial + 1;
    const QPointer<AudioSettingsModel> alive(this);
    retireChoices();
    if (!alive || !m_active || m_retired || m_serial != activation) {
        return;
    }
    observeManager();
    if (!alive || !m_active || m_retired || m_serial != activation) {
        return;
    }
    m_options.scanCurrentType();
    if (!alive || !m_active || m_retired || m_serial != activation) {
        return;
    }
    refresh();
    if (alive && m_active && !m_retired && !m_pendingError.isEmpty()) {
        queueRefresh({});
    }
}

void AudioSettingsModel::retire() {
    m_retired = true;
    m_active = false;
    retireChoices();
}

QString AudioSettingsModel::captureChoice() {
    if (!m_active || m_retired || !m_state) {
        return {};
    }
    const auto token = QString::number(++m_serial);
    m_opening = Opening { token, m_state };
    return token;
}

void AudioSettingsModel::retireChoice(const QString& token) {
    if (m_opening && m_opening->token == token) {
        m_opening.reset();
        ++m_serial;
    }
}

void AudioSettingsModel::retireChoices() {
    m_opening.reset();
    ++m_serial;
    Q_EMIT choiceInvalidated();
}

bool AudioSettingsModel::accepts(const QString& token) const {
    return m_active && !m_retired && m_opening && m_opening->token == token;
}

AudioSettingsModel::Current AudioSettingsModel::current(const QString& token) {
    const QPointer<AudioSettingsModel> alive(this);
    return [alive, token] {
        return alive && alive->m_active && !alive->m_retired && QString::number(alive->m_serial) == token;
    };
}

bool AudioSettingsModel::perform(const QString& token, const Operation& operation, bool projectionMatches) {
    if (!accepts(token)) {
        return false;
    }
    const auto opening = std::exchange(m_opening, {});
    const auto admitted = current(token);
    const QPointer<AudioSettingsModel> alive(this);
    const auto result = operation(*opening->state, admitted);
    if (!alive || !admitted()) {
        return false;
    }
    if (!result.noOp || !projectionMatches) {
        refresh();
    }
    if (alive && m_active && !m_retired && !result.error.isEmpty()) {
        Q_EMIT commandFailed(text(result.error));
    }
    return result.accepted;
}

bool AudioSettingsModel::chooseType(const QString& token, const QString& name) {
    const auto value = original(name);
    const bool projectionMatches = m_snapshot.value(QStringLiteral("type")).toString() == name;
    return perform(token, [this, value](const State& opening, Current current) {
        return opening.types.contains(value) ? m_options.selectType(opening.context, value, std::move(current))
                                            : CycleAudioDeviceOptions::Result {};
    }, projectionMatches);
}

bool AudioSettingsModel::chooseOutput(const QString& token, const QString& name) {
    const auto value = original(name);
    const bool projectionMatches = m_snapshot.value(QStringLiteral("output")).toString() == name;
    return perform(token, [this, value](const State& opening, Current current) {
        return value.isEmpty() || opening.outputs.contains(value)
                ? m_options.selectOutput(opening.context, value, std::move(current)) : CycleAudioDeviceOptions::Result {};
    }, projectionMatches);
}

bool AudioSettingsModel::chooseRate(const QString& token, int value) {
    const bool projectionMatches = m_snapshot.value(QStringLiteral("rate")).toInt() == value;
    return perform(token, [this, value](const State& opening, Current current) {
        return contains(opening.rates, value) ? m_options.selectRate(opening.context, value, std::move(current))
                                              : CycleAudioDeviceOptions::Result {};
    }, projectionMatches);
}

bool AudioSettingsModel::chooseBuffer(const QString& token, int value) {
    const bool projectionMatches = m_snapshot.value(QStringLiteral("buffer")).toInt() == value;
    return perform(token, [this, value](const State& opening, Current current) {
        return contains(opening.buffers, value) ? m_options.selectBuffer(opening.context, value, std::move(current))
                                                : CycleAudioDeviceOptions::Result {};
    }, projectionMatches);
}

bool AudioSettingsModel::toggleOutput(const QString& token, int row) {
    return perform(token, [this, row](const State& opening, Current current) {
        return juce::isPositiveAndBelow(row, int(opening.channels.size()))
                ? m_options.toggleOutput(opening.context, row, std::move(current)) : CycleAudioDeviceOptions::Result {};
    });
}

bool AudioSettingsModel::toggleMidi(const QString& token, const QString& identifier) {
    const auto value = original(identifier);
    return perform(token, [this, value](const State& opening, Current current) {
        const auto found = std::find_if(opening.midi.begin(), opening.midi.end(), [&](const auto& row) {
            return row.identifier == value;
        });
        return found != opening.midi.end() ? m_options.toggleMidi(opening.context, value, std::move(current))
                                           : CycleAudioDeviceOptions::Result {};
    });
}

bool AudioSettingsModel::test(const QString& token) {
    return perform(token, [this](const State& opening, const Current&) { return m_options.test(opening.context); });
}

bool AudioSettingsModel::controlPanel(const QString& token) {
    return perform(token, [this](const State& opening, Current current) {
        return m_options.controlPanel(opening.context, std::move(current));
    });
}

bool AudioSettingsModel::reset(const QString& token) {
    return perform(token, [this](const State& opening, Current current) {
        return m_options.reset(opening.context, std::move(current));
    });
}

bool AudioSettingsModel::bluetooth(const QString& token) {
    return perform(token, [this](const State&, Current current) { return m_options.bluetooth(std::move(current)); });
}

}
