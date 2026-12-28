#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <UI/Presentation/TransportMenuPresentation.h>

namespace CycleQt {

class PlaybackModel;
class PresetBrowserModel;

// Static original command facts and literal routing to the existing owners.
// Main's text-control-first key dispatcher calls handleKey after child controls.
class TransportMenuModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(QVariantList rows READ rows CONSTANT)
    Q_PROPERTY(QVariantMap enabledActions READ enabledActions NOTIFY enabledActionsChanged)

public:
    TransportMenuModel(PlaybackModel& playback, PresetBrowserModel& browser, QObject* parent = nullptr);

    QString title() const { return QString::fromUtf8(TransportMenuPresentation::title); }
    QVariantList rows() const { return m_rows; }
    QVariantMap enabledActions() const { return m_enabledActions; }
    Q_INVOKABLE bool trigger(int action);
    Q_INVOKABLE bool handleKey(int key, int modifiers);

Q_SIGNALS:
    void enabledActionsChanged();
    void browserRequested();

private:
    bool enabled(TransportMenuPresentation::Action action) const;
    void refreshAvailability();

    const QVariantList m_rows;
    QVariantMap m_enabledActions;
    bool m_playbackAvailable {};
    bool m_browserAvailable {};
    QPointer<PlaybackModel> m_playback;
    QPointer<PresetBrowserModel> m_browser;
};

}
