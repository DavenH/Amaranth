#include <QRect>

#include "AboutModel.h"

#include <App/AppConstants.h>
#include <App/CycleEngineBootstrap.h>
#include <App/SingletonRepo.h>
#include <UI/Presentation/AboutPresentation.h>
#include <Util/CycleEnums.h>

namespace CycleQt {

AboutModel::AboutModel(CycleEngineBootstrap& engine, QObject* parent) :
        QObject   (parent)
    ,   m_version (QString::fromUtf8(AboutPresentation::versionLine(
                engine.repository().get<AppConstants>("AppConstants").getAppConstant(Constants::BuildNumber))
                .toRawUTF8())) {
}

QSize AboutModel::windowSize() { return { AboutPresentation::width, AboutPresentation::height }; }

QVariantMap AboutModel::frame() {
    const auto frame = AboutPresentation::frame(AboutPresentation::width, AboutPresentation::height);
    const auto rect = [](const juce::Rectangle<int>& value) {
        return QRect(value.getX(), value.getY(), value.getWidth(), value.getHeight());
    };
    return { { "logo", rect(frame.logo) }, { "version", rect(frame.version) },
             { "attribution", rect(frame.attribution) }, { "close", rect(frame.close) } };
}

QString AboutModel::attribution() { return QString::fromUtf8(AboutPresentation::attribution); }
QString AboutModel::closeText() { return QString::fromUtf8(AboutPresentation::closeLabel); }
QColor AboutModel::textColour() { return QColor::fromRgba(AboutPresentation::textInk().getARGB()); }
qreal AboutModel::textHeight() { return AboutPresentation::textHeight; }
QString AboutModel::menuTitle() { return QString::fromUtf8(AboutPresentation::menuTitle); }
QString AboutModel::menuLabel() { return QString::fromUtf8(AboutPresentation::menuLabel); }
int AboutModel::menuId() { return AboutPresentation::menuId; }

bool AboutModel::trigger(int menuId) {
    if (menuId != AboutPresentation::menuId) {
        return false;
    }
    Q_EMIT openRequested();
    return true;
}

}
