#include <juce_events/juce_events.h>

#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QMetaObject>
#include <QObject>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QThread>
#include <QTimer>
#include <QtQml>

#include <stdexcept>

#include "DemoSetup.h"
#include "HostingDiagnostics.h"
#include "QtRuntime.h"

void initializeHostingResources() { Q_INIT_RESOURCE(hosting_workbench_qml); }
void releaseHostingResources() { Q_CLEANUP_RESOURCE(hosting_workbench_qml); }

struct QtRuntime::State {
    int argc = 1;
    char name[32] = "amaranth-qt-hosting";
    char* argv[2] { name, nullptr };
    std::unique_ptr<QGuiApplication> application;
    QObject events;
    QTimer heartbeat;

    int timerTicks = 0;
    int queuedCalls = 0;
    int deferredDeletes = 0;
    bool pumping = false;
};

std::shared_ptr<QtRuntime> QtRuntime::acquire() {
    if (!juce::MessageManager::getInstance()->isThisTheMessageThread()) {
        throw std::runtime_error("Qt runtime acquisition requires the JUCE message thread");
    }
    static std::weak_ptr<QtRuntime> shared;
    if (auto runtime = shared.lock()) {
        if (!runtime->isOnGuiThread()) {
            throw std::runtime_error("Qt runtime reuse requires its actual GUI thread");
        }
        return runtime;
    }
    auto runtime = std::shared_ptr<QtRuntime>(new QtRuntime);
    shared = runtime;
    return runtime;
}

QtRuntime::QtRuntime() : state(std::make_unique<State>()) {
    if (QCoreApplication::instance() != nullptr) {
        throw std::runtime_error("First prototype requires a plugin-owned Qt runtime; existing host Qt is not supported");
    }
    QCoreApplication::setAttribute(Qt::AA_PluginApplication);
    state->application = std::make_unique<QGuiApplication>(state->argc, state->argv);
    state->application->setQuitOnLastWindowClosed(false);
    auto* application = qobject_cast<QGuiApplication*>(QCoreApplication::instance());
    if (application == nullptr || application->thread() != QThread::currentThread()) {
        throw std::runtime_error("Qt requires a GUI application on the JUCE message thread");
    }
    if (QGuiApplication::platformName() != "xcb"
            || QQuickWindow::graphicsApi() != QSGRendererInterface::OpenGL) {
        throw std::runtime_error("This first hosting prototype requires Qt XCB and OpenGL");
    }
    initializeHostingResources();
    registerDemoTypes();

    QObject::connect(&state->heartbeat, &QTimer::timeout, &state->events, [this, application]() {
        application->setProperty("amaranthTimerTicks", ++state->timerTicks);
    });
    QMetaObject::invokeMethod(&state->events, [this, application]() {
        application->setProperty("amaranthQueuedCalls", ++state->queuedCalls);
    }, Qt::QueuedConnection);
    auto* deferred = new QObject;
    QObject::connect(deferred, &QObject::destroyed, &state->events, [this, application]() {
        application->setProperty("amaranthDeferredDeletes", ++state->deferredDeletes);
    });
    deferred->deleteLater();
    state->heartbeat.start(50);
    startTimer(8);
    juce::Logger::writeToLog("Qt runtime acquired; host-driven X11 dispatch; application owned="
            + juce::String(state->application != nullptr ? "yes" : "no"));
}

bool QtRuntime::isOnGuiThread() const {
    return QThread::currentThread() == state->application->thread();
}

QtRuntime::~QtRuntime() {
    Q_ASSERT_X(isOnGuiThread(), "QtRuntime", "Prototype teardown must run on the actual Qt GUI thread");
    stopTimer();
    state->heartbeat.stop();
    QObject::disconnect(&state->heartbeat, nullptr, nullptr, nullptr);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    // Closed-world prototype: all our views/engines are gone and no host Qt was admitted.
    qmlClearTypeRegistrations();
    releaseHostingResources();
    juce::Logger::writeToLog("Qt runtime cleanup reached application teardown after last owner");
}

void QtRuntime::timerCallback() {
    // JUCE's Linux fallback thread can run after the last host editor detaches.
    if (state->pumping || !isOnGuiThread()) {
        return;
    }
    const juce::ScopedValueSetter<bool> guard(state->pumping, true);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 2);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    writeHostingDiagnostics();
}
