#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSurfaceFormat>
#include <QtQml>

#include "DemoSetup.h"
#include "SurfaceViewport.h"

void configureDemoGraphics() {
    QSurfaceFormat format;
    format.setVersion(3, 2);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);
    QSurfaceFormat::setDefaultFormat(format);
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QQuickStyle::setStyle("Basic");
}

void registerDemoTypes() {
    qmlRegisterType<SurfaceViewport>("Amaranth.Experiments", 1, 0, "SurfaceViewport");
}
