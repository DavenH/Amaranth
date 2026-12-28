#include <cstdint>
#include <optional>
#include <utility>

#include <QDir>
#include <QFileInfo>
#include <QPointer>

#include <App/CycleEngineBootstrap.h>
#include <App/FileBrowserCommands.h>
#include <App/CyclePresetFileCommands.h>
#include <App/SingletonRepo.h>

#include "PresetFileModel.h"

namespace CycleQt {
namespace {

SingletonRepo& fileServices(CycleEngineBootstrap& engine) {
    engine.constructDirectories();
    return engine.repository();
}

QString text(const juce::String& value) {
    return QString::fromStdString(value.toStdString());
}

QUrl url(const juce::File& file) {
    return file == juce::File() ? QUrl() : QUrl::fromLocalFile(text(file.getFullPathName()));
}

}

struct PresetFileModel::State {
    struct OwnedSave {
        CyclePresetFileCommands::Context expected;
        SaveCompletion completion;
    };

    State(CycleEngineBootstrap& engine, PresetSession& session) :
            repo     (fileServices(engine))
        ,   document (repo.get<Document>("Document"))
        ,   commands (repo.get<CyclePresetFileCommands>("CyclePresetFileCommands"))
        ,   session  (session) {
    }

    bool accepts(const QString& candidate) const {
        return !retired && form && candidate == token && document.isCurrentFileContext(form->context);
    }

    void retireForm() {
        form.reset();
        request.reset();
        overwriteTarget = juce::File();
        token.clear();
    }

    void completeOwned(const std::shared_ptr<OwnedSave>& expected, std::optional<SavedReceipt> receipt) {
        if (!expected || owned != expected) {
            return;
        }
        const auto completed = std::exchange(owned, {});
        auto callback = std::move(completed->completion);
        if (callback) {
            callback(std::move(receipt));
        }
    }

    SingletonRepo& repo;
    Document& document;
    CyclePresetFileCommands& commands;
    PresetSession& session;
    std::optional<CyclePresetFileCommands::SaveAsDefaults> form;
    std::optional<CyclePresetFileCommands::Request> request;
    std::shared_ptr<OwnedSave> owned;
    juce::File overwriteTarget;
    std::uint64_t nextToken {};
    QString token;
    QString error;
    bool saving {};
    bool retired {};
    std::unique_ptr<PresetSession::Subscription> subscription;
};

PresetFileModel::PresetFileModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QObject (parent)
    ,   m_state (std::make_shared<State>(engine, session)) {
    m_state->subscription = session.subscribe(*this);
}

PresetFileModel::~PresetFileModel() {
    const auto state = m_state;
    state->retired = true;
    state->subscription.reset();
    state->retireForm();
    const auto owned = state->owned;
    state->completeOwned(owned, std::nullopt);
}

QUrl PresetFileModel::currentFile() const { return url(m_state->document.currentFile()); }
QString PresetFileModel::error() const { return m_state->error; }
bool PresetFileModel::saving() const { return m_state->saving; }
QString PresetFileModel::formToken() const { return m_state->token; }

QVariantList PresetFileModel::defaultLocations() const {
    juce::StringArray names;
    juce::StringArray paths;
    juce::FileBrowserComponent::getDefaultRoots(names, paths);
    QVariantList choices;
    for (int index = 0; index < names.size(); ++index) {
        choices.push_back(QVariantMap {
            { QStringLiteral("label"), text(names[index]) },
            { QStringLiteral("file"), paths[index].isNotEmpty() ? url(juce::File(paths[index])) : QUrl() }
        });
    }
    return choices;
}

bool PresetFileModel::isDirectory(const QUrl& file) const {
    return file.isLocalFile() && QFileInfo(file.toLocalFile()).isDir();
}

QVariantMap PresetFileModel::location(const QUrl& file) const {
    if (!file.isLocalFile()) {
        return {};
    }
    const QFileInfo info(file.toLocalFile());
    return {
        { QStringLiteral("folder"), QUrl::fromLocalFile(info.absolutePath()) },
        { QStringLiteral("name"), info.fileName() },
        { QStringLiteral("path"), info.absoluteFilePath() }
    };
}

QUrl PresetFileModel::fileInFolder(const QUrl& folder, const QString& name) const {
    return folder.isLocalFile() ? QUrl::fromLocalFile(QDir(folder.toLocalFile()).absoluteFilePath(name)) : QUrl();
}

QVariantMap PresetFileModel::createFolder(const QString& token, const QUrl& parent, const QString& name) {
    if (m_state->saving || !m_state->accepts(token) || !parent.isLocalFile()) {
        return {};
    }
    const auto result = FileBrowserCommands::createFolder(juce::File(parent.toLocalFile().toStdString()),
            juce::String(name.toStdString()));
    return {
        { QStringLiteral("created"), result.status == FileBrowserCommands::NewFolder::Status::Created },
        { QStringLiteral("folder"), url(result.folder) },
        { QStringLiteral("error"), result.status == FileBrowserCommands::NewFolder::Status::Failed
                ? tr("Couldn't create the folder!") : QString() }
    };
}

QVariantMap PresetFileModel::requestSaveAs() {
    if (m_state->owned) {
        return {};
    }
    return beginSaveAs();
}

QVariantMap PresetFileModel::beginSaveAs() {
    const auto state = m_state;
    if (state->retired || state->saving) {
        return {};
    }
    const auto owned = state->owned;
    if (owned && !state->commands.isCurrent(owned->expected)) {
        state->completeOwned(owned, std::nullopt);
        return {};
    }
    auto defaults = state->commands.saveAsDefaults();
    if (!state->document.isCurrentFileContext(defaults.context)) {
        return {};
    }
    state->retireForm();
    state->form = std::move(defaults);
    state->token = QString::number(++state->nextToken);
    state->error.clear();
    const auto& form = *state->form;
    const QVariantMap fields {
        { QStringLiteral("token"), state->token },
        { QStringLiteral("file"), url(form.initialFile) },
        { QStringLiteral("author"), text(form.details.getAuthor()) },
        { QStringLiteral("pack"), text(form.details.getPack()) },
        { QStringLiteral("tags"), text(form.details.getTags().joinIntoString(", ")) }
    };
    const QPointer<PresetFileModel> alive(this);
    Q_EMIT stateChanged();
    if (alive && state->owned == owned && state->accepts(fields.value(QStringLiteral("token")).toString())) {
        Q_EMIT saveAsRequested(fields);
    }
    return fields;
}

bool PresetFileModel::requestSave() {
    if (m_state->owned) {
        return false;
    }
    return performSave({}, false);
}

bool PresetFileModel::requestSave(const CyclePresetFileCommands::Context& expected, SaveCompletion completion) {
    const auto state = m_state;
    if (state->retired || state->saving || state->owned || state->form
            || !completion || !state->commands.isCurrent(expected)) {
        return false;
    }
    state->owned = std::make_shared<State::OwnedSave>(State::OwnedSave { expected, std::move(completion) });
    performSave({}, false);
    return true;
}

bool PresetFileModel::submitSaveAs(const QString& token, const QUrl& file,
        const QString& author, const QString& pack, const QString& tags) {
    const auto state = m_state;
    if (state->saving || !state->accepts(token)) {
        return false;
    }
    if (!file.isLocalFile() || file.toLocalFile().isEmpty()) {
        const auto owned = state->owned;
        state->error = tr("Choose a local Cycle preset file.");
        const QPointer<PresetFileModel> alive(this);
        Q_EMIT stateChanged();
        if (alive) {
            Q_EMIT errorOccurred(state->error);
        }
        if (alive) {
            state->completeOwned(owned, std::nullopt);
        }
        return false;
    }
    state->request = CyclePresetFileCommands::Request {
        juce::File(file.toLocalFile().toStdString()), juce::String(author.toStdString()),
        juce::String(pack.toStdString()), juce::String(tags.toStdString()), {}
    };
    state->overwriteTarget = juce::File();
    return performSave(token, true);
}

bool PresetFileModel::confirmOverwrite(const QString& token) {
    const auto state = m_state;
    if (state->saving || !state->accepts(token) || !state->request
            || state->overwriteTarget == juce::File()) {
        return false;
    }
    state->request->overwriteApproved = std::exchange(state->overwriteTarget, {});
    return performSave(token, true);
}

void PresetFileModel::cancel(const QString& token) {
    if (!m_state->saving && !token.isEmpty() && token == m_state->token) {
        const auto state = m_state;
        const auto owned = state->owned;
        const auto retired = token;
        state->retireForm();
        const QPointer<PresetFileModel> alive(this);
        Q_EMIT stateChanged();
        if (alive) {
            Q_EMIT saveCancelled(retired);
        }
        if (alive) {
            state->completeOwned(owned, std::nullopt);
        }
    }
}

bool PresetFileModel::performSave(const QString& token, bool useForm) {
    using Result = CyclePresetFileCommands::Result;
    const auto state = m_state;
    if (state->retired || state->saving || (useForm && (!state->accepts(token) || !state->request))) {
        return false;
    }
    const auto owned = state->owned;
    const auto context = owned ? owned->expected : state->commands.capture();
    const auto form = state->form;
    const auto request = state->request;
    state->saving = true;
    state->error.clear();
    const QPointer<PresetFileModel> alive(this);
    Q_EMIT stateChanged();
    if (!alive) {
        return false;
    }
    const auto result = useForm
            ? state->session.savePresetAs(state->commands, *form, *request)
            : state->session.savePreset(state->commands, context);
    if (!alive) {
        return bool(result);
    }
    state->saving = false;
    if (result) {
        state->retireForm();
        Q_EMIT stateChanged();
        if (alive) {
            Q_EMIT saved(url(result.file), result.newFile);
        }
        if (alive) {
            state->completeOwned(owned, result.receipt);
        }
        return true;
    }
    if (result.status == Result::Status::NeedsSaveAs) {
        Q_EMIT stateChanged();
        if (alive && state->owned == owned) {
            beginSaveAs();
        }
        return true;
    }
    if (result.status == Result::Status::NeedsOverwrite && state->accepts(token)) {
        state->overwriteTarget = result.file;
        Q_EMIT stateChanged();
        if (alive && state->accepts(token)) {
            Q_EMIT overwriteRequested(token, url(result.file));
        }
        return false;
    }
    if (result.status == Result::Status::Stale) {
        state->retireForm();
    }
    state->error = text(result.error);
    Q_EMIT stateChanged();
    if (alive && !state->error.isEmpty()) {
        Q_EMIT errorOccurred(state->error);
    }
    if (alive) {
        state->completeOwned(owned, std::nullopt);
    }
    return false;
}

void PresetFileModel::sessionChanged(unsigned changes) {
    if ((changes & PresetSession::DocumentChanged) != 0) {
        const auto state = m_state;
        const auto owned = state->owned;
        QString retired;
        if (m_state->form && !m_state->document.isCurrentFileContext(m_state->form->context)) {
            if (!m_state->saving) {
                retired = m_state->token;
            }
            m_state->retireForm();
        }
        const QPointer<PresetFileModel> alive(this);
        Q_EMIT stateChanged();
        if (alive && !retired.isEmpty()) {
            Q_EMIT saveCancelled(retired);
        }
        if (alive && owned && !state->commands.isCurrent(owned->expected)) {
            state->completeOwned(owned, std::nullopt);
        }
    }
}

}
