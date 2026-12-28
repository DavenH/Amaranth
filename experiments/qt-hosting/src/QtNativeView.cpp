#include <QEvent>
#include <QQuickView>
#include <QSurfaceFormat>

#include <stdexcept>

#include "HostingDiagnostics.h"
#include "QtNativeView.h"

QtNativeView::QtNativeView() :
        juce::ComponentMovementWatcher(this)
    ,   view(std::make_unique<QQuickView>()) {
    setWantsKeyboardFocus(false);
    view->installEventFilter(this);
    view->setObjectName("amaranthHostingView");
    QSurfaceFormat format;
    format.setVersion(3, 2);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);
    view->setFormat(format);
    view->setColor(QColor("#14171b"));
    view->setResizeMode(QQuickView::SizeRootObjectToView);
    view->resize(1200, 800);
    view->setSource(QUrl("qrc:/amaranth/qt-quick/qml/Workbench.qml"));
    if (view->status() != QQuickView::Ready) {
        throw std::runtime_error("Cannot load the shared Qt Quick workbench");
    }
    embedding = std::make_unique<juce::XEmbedComponent>(true, false);
    addAndMakeVisible(*embedding);
    foreignParent.reset(QWindow::fromWinId(embedding->getHostWindowID()));
    if (foreignParent == nullptr) {
        throw std::runtime_error("Qt could not wrap the XEmbed native container");
    }
    view->setParent(foreignParent.get());
}

QtNativeView::~QtNativeView() {
    view->setVisible(false);
    embedding->removeClient();
    view->releaseResources();
    view.reset();
    foreignParent.reset();
    embedding.reset();
    writeHostingDiagnostics(true);
}

bool QtNativeView::eventFilter(QObject* object, QEvent* event) {
    if (object == view.get() && event->type() == QEvent::MouseButtonPress) {
        embedding->grabKeyboardFocus();

        view->setProperty("hostingMousePresses", view->property("hostingMousePresses").toInt() + 1);
        view->setProperty("hostingJuceFocus", embedding->hasKeyboardFocus(false));
    }
    if (object == view.get() && event->type() == QEvent::KeyPress) {
        view->setProperty("hostingKeyPresses", view->property("hostingKeyPresses").toInt() + 1);
    }
    return false;
}

void QtNativeView::componentMovedOrResized(bool, bool) {
    if (embedding != nullptr) {
        embedding->setBounds(getLocalBounds());
    }
}

void QtNativeView::componentPeerChanged() {
    componentMovedOrResized(true, true);
    componentVisibilityChanged();
}

void QtNativeView::componentVisibilityChanged() {
    view->setVisible(isShowing());
}
