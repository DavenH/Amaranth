#pragma once

#include <memory>
#include <thread>

#include <QObject>
#include <QString>
#include <QTimer>

#include <UI/IConsole.h>
#include <UI/Presentation/ConsoleState.h>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;
class Document;
class SingletonRepo;

namespace CycleQt {

class ConsoleModel final :
        public QObject
    ,   public IConsole
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(QString text READ text NOTIFY presentationChanged)
    Q_PROPERTY(QString keys READ keys NOTIFY presentationChanged)
    Q_PROPERTY(float textOpacity READ textOpacity NOTIFY presentationChanged)
    Q_PROPERTY(bool mouseLeft READ mouseLeft NOTIFY presentationChanged)
    Q_PROPERTY(bool mouseRight READ mouseRight NOTIFY presentationChanged)
    Q_PROPERTY(bool mouseScroll READ mouseScroll NOTIFY presentationChanged)
    Q_PROPERTY(bool mouseMiddle READ mouseMiddle NOTIFY presentationChanged)

public:
    // Construct before activating output. The engine, session and previous
    // borrowed sink outlive this projection, including while audio is active.
    // All access is serialized on its construction/control thread; this is not an audio-thread sink.
    explicit ConsoleModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~ConsoleModel() override;

    QString text() const;
    QString keys() const;
    float textOpacity() const { return m_snapshot->opacity; }
    bool mouseLeft() const { return m_snapshot->usage.left; }
    bool mouseRight() const { return m_snapshot->usage.right; }
    bool mouseScroll() const { return m_snapshot->usage.scroll; }
    bool mouseMiddle() const { return m_snapshot->usage.middle; }

    // Acquire on the control thread; the owning immutable result may outlive this model.
    std::shared_ptr<const ConsoleState::Snapshot> snapshot() const { return m_snapshot; }

    using IConsole::write;

    Q_INVOKABLE void write(const QString& message, int priority = IConsole::DefaultPriority);
    Q_INVOKABLE void setKeys(const QString& keys);
    Q_INVOKABLE void setMouseUsage(bool left, bool right, bool scroll, bool middle) override;
    Q_INVOKABLE void updateAll(const QString& keys, const QString& message,
                              bool left, bool right, bool scroll, bool middle,
                              int priority = IConsole::DefaultPriority);
    Q_INVOKABLE void reset() override;

    void write(const juce::String& message, int priority) override;
    void setKeys(const juce::String& keys) override;
    void setMouseUsage(const MouseUsage& usage) override;
    void updateAll(const juce::String& keys, const juce::String& message, const MouseUsage& usage) override;

Q_SIGNALS:
    void presentationChanged();
    void urgentUpdateRequested();

private:
    bool onControlThread() const;
    ConsoleState::Metadata metadata() const;
    void timerTick();
    void sessionChanged(unsigned changes) override;
    void applyUpdate(const juce::String& keys, const juce::String& message,
                     const MouseUsage& usage, int priority);
    void applyTransition(const ConsoleState::Transition& transition = {});

    const std::thread::id m_controlThread;
    ConsoleState m_state;
    QTimer m_timer;
    std::shared_ptr<const ConsoleState::Snapshot> m_snapshot;

    SingletonRepo& m_repository;
    Document& m_document;
    IConsole* m_previousConsole;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
