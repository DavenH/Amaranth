#include <cassert>
#include <stdexcept>

#include <QByteArray>
#include <QPointer>

#include <App/CycleEngineBootstrap.h>
#include <App/Doc/Document.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>

#include "ConsoleModel.h"

namespace CycleQt {
namespace {

juce::String libraryString(const QString& value) {
    const auto utf8 = value.toUtf8();
    return juce::String::fromUTF8(utf8.constData(), int(utf8.size()));
}

bool sameSnapshot(const ConsoleState::Snapshot& first, const ConsoleState::Snapshot& second) {
    return first.text == second.text && first.keys == second.keys
            && first.opacity == second.opacity && first.priority == second.priority
            && first.usage.left == second.usage.left && first.usage.right == second.usage.right
            && first.usage.scroll == second.usage.scroll && first.usage.middle == second.usage.middle;
}

}

ConsoleModel::ConsoleModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QObject           (parent)
    ,   IConsole          (&engine.repository(), "ConsoleModel")
    ,   m_controlThread   (std::this_thread::get_id())
    ,   m_timer           (this)
    ,   m_repository      (engine.repository())
    ,   m_document        (m_repository.get<Document>("Document"))
    ,   m_previousConsole (m_repository.getConsolePtr()) {
    if (m_repository.get<AudioHub>("AudioHub").getAudioSourceProcessor() != nullptr) {
        throw std::invalid_argument("Construct the native console before activating audio");
    }
    setObjectName(QStringLiteral("consoleModel"));
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &ConsoleModel::timerTick);
    m_state.refreshIdleMetadata(metadata());
    m_snapshot = std::make_shared<const ConsoleState::Snapshot>(m_state.snapshot());
    m_subscription = session.subscribe(*this);
    m_repository.setConsole(this);
}

ConsoleModel::~ConsoleModel() {
    assert(onControlThread());
    m_timer.stop();
    m_subscription.reset();
    if (m_repository.getConsolePtr() == this) {
        m_repository.setConsole(m_previousConsole);
    }
}

QString ConsoleModel::text() const {
    return QString::fromUtf8(m_snapshot->text.toRawUTF8());
}

QString ConsoleModel::keys() const {
    return QString::fromUtf8(m_snapshot->keys.toRawUTF8());
}

bool ConsoleModel::onControlThread() const {
    const bool serialized = std::this_thread::get_id() == m_controlThread;
    // Reject before string conversion, snapshot allocation, Qt signals, or timer access.
    assert(serialized && "ConsoleModel requires serialized control-thread use");
    return serialized;
}

ConsoleState::Metadata ConsoleModel::metadata() const {
    const auto& details = m_document.getDetails();
    return { details.getName(), details.getAuthor() };
}

void ConsoleModel::write(const QString& message, int priority) {
    if (onControlThread()) {
        write(libraryString(message), priority);
    }
}

void ConsoleModel::write(const juce::String& message, int priority) {
    if (onControlThread()) {
        applyTransition(m_state.write(message, priority));
    }
}

void ConsoleModel::setKeys(const QString& keys) {
    if (onControlThread()) {
        setKeys(libraryString(keys));
    }
}

void ConsoleModel::setKeys(const juce::String& keys) {
    if (onControlThread()) {
        m_state.setKeys(keys);
        applyTransition();
    }
}

void ConsoleModel::setMouseUsage(bool left, bool right, bool scroll, bool middle) {
    setMouseUsage(MouseUsage(left, right, scroll, middle));
}

void ConsoleModel::setMouseUsage(const MouseUsage& usage) {
    if (onControlThread()) {
        m_state.setMouseUsage(usage);
        applyTransition();
    }
}

void ConsoleModel::updateAll(const QString& keys, const QString& message,
                            bool left, bool right, bool scroll, bool middle, int priority) {
    if (onControlThread()) {
        applyUpdate(libraryString(keys), libraryString(message), MouseUsage(left, right, scroll, middle), priority);
    }
}

void ConsoleModel::updateAll(const juce::String& keys, const juce::String& message, const MouseUsage& usage) {
    if (onControlThread()) {
        applyUpdate(keys, message, usage, IConsole::DefaultPriority);
    }
}

void ConsoleModel::applyUpdate(const juce::String& keys, const juce::String& message,
                               const MouseUsage& usage, int priority) {
    m_state.setKeys(keys);
    m_state.setMouseUsage(usage);
    applyTransition(m_state.write(message, priority));
}

void ConsoleModel::reset() {
    if (onControlThread()) {
        applyTransition(m_state.reset([this] { return metadata(); }));
    }
}

void ConsoleModel::timerTick() {
    if (onControlThread()) {
        applyTransition(m_state.tick([this] { return metadata(); }));
    }
}

void ConsoleModel::sessionChanged(unsigned changes) {
    if (onControlThread() && (changes & PresetSession::DocumentChanged) != 0) {
        applyTransition(m_state.refreshIdleMetadata(metadata()));
    }
}

void ConsoleModel::applyTransition(const ConsoleState::Transition& transition) {
    if (transition.timerMs > 0) {
        m_timer.start(transition.timerMs);
    }
    const bool changed = !sameSnapshot(*m_snapshot, m_state.snapshot());
    if (changed) {
        m_snapshot = std::make_shared<const ConsoleState::Snapshot>(m_state.snapshot());
    }

    const QPointer<ConsoleModel> alive(this);
    if (changed || transition.repaint) {
        Q_EMIT presentationChanged();
    }
    if (alive && transition.accepted && transition.urgent) {
        Q_EMIT urgentUpdateRequested();
    }
}

}
