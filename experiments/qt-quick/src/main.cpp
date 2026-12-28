#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTimer>

#include "DemoSetup.h"

namespace {

void captureWindow(QQuickWindow* window, const QString& path) {
    const QImage image = window->grabWindow();
    const QFileInfo destination(path);
    const bool directoryReady = QDir().mkpath(destination.absolutePath());
    if (image.isNull() || !directoryReady || !image.save(destination.absoluteFilePath())) {
        qCritical() << "Cannot capture Qt Quick window to" << path;
        QCoreApplication::exit(2);
        return;
    }
    qInfo() << "Captured" << destination.absoluteFilePath() << image.size()
            << "device scale" << window->devicePixelRatio();
    QCoreApplication::quit();
}

} // namespace

int main(int argc, char** argv) {
    configureDemoGraphics();
    QGuiApplication application(argc, argv);
    QCoreApplication::setApplicationName("Amaranth Qt Quick Lab");
    registerDemoTypes();

    QCommandLineParser parser;
    parser.setApplicationDescription("Isolated GPU viewport and Qt Quick controls experiment");
    parser.addHelpOption();
    parser.addOption({ "screenshot", "Capture the composited window after 1.5 seconds and exit.", "path" });
    parser.addOption({ "quit-after-ms", "Exit automatically after a bounded duration.", "milliseconds" });
    parser.process(application);

    QQmlApplicationEngine engine;
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if (window == nullptr) {
        return 1;
    }
    qInfo() << "Qt" << qVersion() << "Quick OpenGL composition; standalone experiment, no audio";
    if (parser.isSet("screenshot")) {
        const QString path = parser.value("screenshot");
        QTimer::singleShot(1500, window, [window, path]() { captureWindow(window, path); });
    }
    if (parser.isSet("quit-after-ms")) {
        bool valid = false;
        const int duration = parser.value("quit-after-ms").toInt(&valid);
        if (!valid || duration <= 0) {
            qCritical() << "--quit-after-ms must be a positive integer";
            return 1;
        }
        QTimer::singleShot(duration, &application, &QCoreApplication::quit);
    }
    return application.exec();
}
