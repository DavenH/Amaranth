#pragma once

#include <QObject>
#include <QTimer>

namespace CycleQt {

// One application-owned bridge to JUCE's existing public dispatcher.
// It owns no device, widget, domain update policy or secondary message thread.
class JuceEventPump final : public QObject {
public:
    explicit JuceEventPump(QObject* parent = nullptr);
    void stop();

private:
    void dispatch();

    QTimer m_timer;
    bool m_running { true };
    bool m_dispatching {};
};

}
