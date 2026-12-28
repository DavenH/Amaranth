#pragma once

#include <memory>

#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <UI/Presentation/FileMenuPresentation.h>

#include "domain/PresetSession.h"

namespace CycleQt {

class PresetFileModel;
class PresetOpenController;

// Original command facts and literal delegation. Existing file owners retain
// document admission, modal receipts, loading, saving and close continuation.
class FileMenuModel final :
        public QObject
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(QVariantList rows READ rows CONSTANT)
    Q_PROPERTY(QVariantMap enabledActions READ enabledActions NOTIFY enabledActionsChanged)

public:
    FileMenuModel(PresetSession& session, PresetOpenController& opener, PresetFileModel& files,
                  QObject* parent = nullptr);
    ~FileMenuModel() override;

    QString title() const { return QString::fromUtf8(FileMenuPresentation::title); }
    QVariantList rows() const { return m_rows; }
    QVariantMap enabledActions() const { return m_enabledActions; }
    Q_INVOKABLE bool trigger(int value);

Q_SIGNALS:
    void enabledActionsChanged();
    void openRequested();

private:
    bool enabled(FileMenuPresentation::Action action) const;
    void refreshAvailability();
    void sessionChanged(unsigned changes) override;

    const QVariantList m_rows;
    QVariantMap m_enabledActions;
    bool m_accepting {};
    bool m_busy { true };
    bool m_modified {};
    PresetSession& m_session;
    QPointer<PresetOpenController> m_opener;
    QPointer<PresetFileModel> m_files;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
};

}
