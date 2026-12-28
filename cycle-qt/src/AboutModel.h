#pragma once

#include <QColor>
#include <QObject>
#include <QSize>
#include <QString>
#include <QVariantMap>

class CycleEngineBootstrap;

namespace CycleQt {

// Immutable original presentation facts; this projection has no preset or DSP owner.
class AboutModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QSize windowSize READ windowSize CONSTANT)
    Q_PROPERTY(QVariantMap frame READ frame CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString attribution READ attribution CONSTANT)
    Q_PROPERTY(QString closeText READ closeText CONSTANT)
    Q_PROPERTY(QColor textColour READ textColour CONSTANT)
    Q_PROPERTY(qreal textHeight READ textHeight CONSTANT)
    Q_PROPERTY(QString menuTitle READ menuTitle CONSTANT)
    Q_PROPERTY(QString menuLabel READ menuLabel CONSTANT)
    Q_PROPERTY(int menuId READ menuId CONSTANT)

public:
    explicit AboutModel(CycleEngineBootstrap& engine, QObject* parent = nullptr);

    static QSize windowSize();
    static QVariantMap frame();
    QString version() const { return m_version; }
    static QString attribution();
    static QString closeText();
    static QColor textColour();
    static qreal textHeight();
    static QString menuTitle();
    static QString menuLabel();
    static int menuId();
    Q_INVOKABLE bool trigger(int menuId);

Q_SIGNALS:
    void openRequested();

private:
    const QString m_version;
};

}
