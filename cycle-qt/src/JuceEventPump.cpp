#include <QPointer>

#include "JuceHeader.h"

#include "JuceEventPump.h"

namespace CycleQt {

JuceEventPump::JuceEventPump(QObject* parent) : QObject(parent) {
    m_timer.setInterval(20);
    connect(&m_timer, &QTimer::timeout, this, [this] { dispatch(); });
    m_timer.start();
}

void JuceEventPump::stop() {
    m_running = false;
    m_timer.stop();
}

void JuceEventPump::dispatch() {
    if (!m_running || m_dispatching) {
        return;
    }
    auto* manager = juce::MessageManager::getInstanceWithoutCreating();
    if (manager == nullptr || manager->hasStopMessageBeenSent()) {
        stop();
        return;
    }
    m_dispatching = true;
    const QPointer<JuceEventPump> alive(this);
    manager->runDispatchLoopUntil(0);
    if (alive) {
        m_dispatching = false;
    }
}

}
