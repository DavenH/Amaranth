#pragma once

#include <functional>
#include <memory>
#include <optional>

#include <QObject>
#include <QUrl>
#include <QVariantMap>

#include "domain/PresetSession.h"

class CycleEngineBootstrap;

namespace CycleQt {

// Serialized UI projection over shared preset file commands. Each Save-as form
// owns immutable document identity; a held callback cannot target a later form.
class PresetFileModel final :
        public QObject
    ,   private PresetSession::Listener {
    Q_OBJECT
    Q_PROPERTY(QUrl currentFile READ currentFile NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(bool saving READ saving NOTIFY stateChanged)
    Q_PROPERTY(QString formToken READ formToken NOTIFY stateChanged)

public:
    using SavedReceipt = CyclePresetFileCommands::SavedReceipt;
    using SaveCompletion = std::function<void(std::optional<SavedReceipt>)>;

    PresetFileModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent = nullptr);
    ~PresetFileModel() override;

    QUrl currentFile() const;
    QString error() const;
    bool saving() const;
    QString formToken() const;

    // Local-file URL translation for the toolkit directory model, without
    // encoding or duplicating preset naming/filter/overwrite policy.
    Q_INVOKABLE QVariantMap location(const QUrl& file) const;
    Q_INVOKABLE QVariantList defaultLocations() const;
    Q_INVOKABLE bool isDirectory(const QUrl& file) const;
    Q_INVOKABLE QUrl fileInFolder(const QUrl& folder, const QString& name) const;
    Q_INVOKABLE QVariantMap createFolder(const QString& token, const QUrl& parent, const QString& name);

    Q_INVOKABLE bool requestSave();
    // An accepted request owns its completion through Save As and overwrite.
    // False refuses ownership; an accepted request reports its terminal result once.
    bool requestSave(const CyclePresetFileCommands::Context& expected, SaveCompletion completion);
    Q_INVOKABLE QVariantMap requestSaveAs();
    Q_INVOKABLE bool submitSaveAs(const QString& token, const QUrl& file,
                                 const QString& author, const QString& pack, const QString& tags);
    Q_INVOKABLE bool confirmOverwrite(const QString& token);
    Q_INVOKABLE void cancel(const QString& token);

Q_SIGNALS:
    void stateChanged();
    void saveAsRequested(const QVariantMap& form);
    void overwriteRequested(const QString& token, const QUrl& file);
    void saved(const QUrl& file, bool newFile);
    void saveCancelled(const QString& token);
    void errorOccurred(const QString& message);

private:
    struct State;
    QVariantMap beginSaveAs();
    bool performSave(const QString& token, bool useForm);
    void sessionChanged(unsigned changes) override;

    std::shared_ptr<State> m_state;
};

}
