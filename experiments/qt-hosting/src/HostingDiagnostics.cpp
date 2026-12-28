#include <QDateTime>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickItem>
#include <QQuickView>
#include <QSaveFile>
#include <QVariant>

#include "HostingDiagnostics.h"

namespace {

QJsonObject controlBounds(QQuickView& view, QObject& root) {
    QJsonObject controls;
    for (const auto* name : { "nameField", "orbitArea", "heightSlider", "animationToggle",
            "wireframeToggle", "annotation", "resetView", "textMode" }) {
        if (auto* item = root.findChild<QQuickItem*>(QString::fromLatin1(name))) {
            const auto scene = item->mapToScene(QPointF(0, 0));
            const auto global = view.mapToGlobal(scene.toPoint());
            controls[name] = QJsonObject { { "x", global.x() }, { "y", global.y() },
                    { "width", item->width() }, { "height", item->height() } };
        }
    }
    return controls;
}

QJsonObject viewState(QQuickView& view) {
    auto* root = view.rootObject();
    const auto global = view.mapToGlobal(QPoint(0, 0));
    QJsonObject result { { "globalX", global.x() }, { "globalY", global.y() },
            { "width", view.width() }, { "height", view.height() },
            { "visible", view.isVisible() }, { "devicePixelRatio", view.devicePixelRatio() },
            { "nativeWindowId", static_cast<qint64>(view.winId()) }, { "active", view.isActive() },
            { "focusItem", view.activeFocusItem() != nullptr ? view.activeFocusItem()->objectName() : QString() } };
    if (root == nullptr) {
        return result;
    }
    result["controls"] = controlBounds(view, *root);
    result["mousePresses"] = view.property("hostingMousePresses").toInt();
    result["keyPresses"] = view.property("hostingKeyPresses").toInt();
    result["juceFocus"] = view.property("hostingJuceFocus").toBool();
    if (auto* surface = root->findChild<QObject*>("surfaceViewport")) {
        for (const auto* key : { "phase", "yaw", "pitch", "heightScale", "wireframe" }) {
            result[key] = QJsonValue::fromVariant(surface->property(key));
        }
    }
    if (auto* field = root->findChild<QObject*>("nameField")) {
        result["name"] = field->property("text").toString();
    }
    if (auto* animation = root->findChild<QObject*>("animationToggle")) {
        result["animation"] = animation->property("checked").toBool();
    }
    return result;
}

} // namespace

void writeHostingDiagnostics(bool force) {
    static const QString path = qEnvironmentVariable("AMARANTH_QT_HOSTING_TRACE");
    if (path.isEmpty()) {
        return;
    }
    static qint64 lastWrite = 0;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!force && now - lastWrite < 100) {
        return;
    }
    lastWrite = now;
    QJsonArray views;
    for (auto* window : QGuiApplication::allWindows()) {
        if (auto* view = qobject_cast<QQuickView*>(window);
                view != nullptr && view->objectName() == "amaranthHostingView") {
            views.append(viewState(*view));
        }
    }
    const auto* application = QCoreApplication::instance();
    const QJsonObject report { { "views", views }, { "timestampMs", now },
            { "timerTicks", application->property("amaranthTimerTicks").toInt() },
            { "queuedCalls", application->property("amaranthQueuedCalls").toInt() },
            { "deferredDeletes", application->property("amaranthDeferredDeletes").toInt() } };
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)
            || file.write(QJsonDocument(report).toJson()) < 0 || !file.commit()) {
        qWarning() << "Cannot write opt-in Qt hosting diagnostics" << path;
    }
}
