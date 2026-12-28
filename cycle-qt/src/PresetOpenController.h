#pragma once

#include <functional>
#include <memory>
#include <optional>

#include <QObject>
#include <QString>
#include <QUrl>

#include "domain/PresetSession.h"

namespace CycleQt {

// One replacement request. The session owns read/admission, history and audio;
// the save model owns its form and checked persistence completion.
class PresetOpenController final : public QObject, private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(bool confirmationPending READ confirmationPending NOTIFY stateChanged)
    Q_PROPERTY(bool closePending READ closePending NOTIFY stateChanged)
    Q_PROPERTY(bool newPending READ newPending NOTIFY stateChanged)
    Q_PROPERTY(bool revertPending READ revertPending NOTIFY stateChanged)
    Q_PROPERTY(bool waitingForSave READ waitingForSave NOTIFY stateChanged)
    Q_PROPERTY(bool acceptingRequests READ acceptingRequests NOTIFY stateChanged)
    Q_PROPERTY(QUrl pendingFile READ pendingFile NOTIFY stateChanged)
    Q_PROPERTY(QString requestToken READ requestToken NOTIFY stateChanged)
    Q_PROPERTY(QString confirmationTitle READ confirmationTitle NOTIFY stateChanged)
    Q_PROPERTY(QString confirmationMessage READ confirmationMessage NOTIFY stateChanged)
    Q_PROPERTY(QString saveActionText READ saveActionText NOTIFY stateChanged)
    Q_PROPERTY(QString dontSaveActionText READ dontSaveActionText CONSTANT)
    Q_PROPERTY(QString cancelActionText READ cancelActionText CONSTANT)
    Q_PROPERTY(QString revertActionText READ revertActionText CONSTANT)
    Q_PROPERTY(bool opening READ opening NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)

public:
    using Context = CyclePresetFileCommands::Context;
    using SavedReceipt = CyclePresetFileCommands::SavedReceipt;
    using Opened = std::function<void()>;
    using SaveCompletion = std::function<void(std::optional<SavedReceipt>)>;
    using SaveStarter = std::function<bool(const Context&, SaveCompletion)>;

    explicit PresetOpenController(PresetSession& session, QObject* parent = nullptr);
    PresetOpenController(PresetSession& session, SaveStarter save, QObject* parent = nullptr);
    ~PresetOpenController() override;

    bool confirmationPending() const { return m_request.has_value(); }
    bool closePending() const;
    bool newPending() const;
    bool revertPending() const;
    bool waitingForSave() const { return m_waitingForSave; }
    bool acceptingRequests() const { return !m_opening && !confirmationPending(); }
    QUrl pendingFile() const;
    QString requestToken() const;
    QString confirmationTitle() const;
    QString confirmationMessage() const;
    QString saveActionText() const;
    static QString dontSaveActionText();
    static QString cancelActionText();
    static QString revertActionText();
    bool opening() const { return m_opening; }
    QString error() const { return m_error; }

    Q_INVOKABLE bool requestOpen(const QUrl& file);
    bool requestOpen(const QUrl& file, Opened onOpened);
    Q_INVOKABLE bool requestNew();
    Q_INVOKABLE bool requestRevert();
    Q_INVOKABLE bool requestClose();
    Q_INVOKABLE bool requestSave(const QString& token);
    Q_INVOKABLE bool confirmDiscard(const QString& token);
    Q_INVOKABLE bool confirmRevert(const QString& token);
    Q_INVOKABLE void cancel(const QString& token);
    Q_INVOKABLE bool isCloseApproved(const QString& token) const;
    Q_INVOKABLE bool consumeCloseApproval(const QString& token);

    // Immediate C++ callers have no held UI receipt. Async callers pass the
    // token captured when their own request was accepted.
    bool requestSave() { return requestSave(requestToken()); }
    bool confirmDiscard() { return confirmDiscard(requestToken()); }
    void cancel() { cancel(requestToken()); }

Q_SIGNALS:
    void stateChanged();
    void confirmationRequested(const QUrl& file, const QString& token);
    void closeApproved(const QString& token);
    void presetOpened(const QUrl& file);
    void errorOccurred(const QString& message);

private:
    enum class Kind { Open, New, Revert, Close };

    struct Request {
        Kind kind;
        QUrl file;
        Context context;
        Opened onOpened;
        quint64 generation;
    };

    struct CloseApproval {
        Context context;
        quint64 generation;
    };

    bool begin(Kind kind, const QUrl& file, Opened onOpened = {});
    bool matches(const QString& token) const;
    bool confirm(const QString& token, bool reverting);
    void finishSave(quint64 generation, std::optional<SavedReceipt> receipt);
    bool execute(Request request);
    bool approveClose(const Request& request);
    bool openFile(const Request& request);
    bool reject(const QString& message);
    void sessionChanged(unsigned changes) override;

    PresetSession& m_session;
    SaveStarter m_save;
    std::unique_ptr<PresetSession::Subscription> m_subscription;
    std::optional<Request> m_request;
    std::optional<CloseApproval> m_closeApproval;
    quint64 m_requestGeneration {};
    QString m_error;
    bool m_opening {};
    bool m_waitingForSave {};
};

}
