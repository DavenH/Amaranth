#include <utility>

#include <QKeySequence>

#include "FileMenuModel.h"
#include "PresetFileModel.h"
#include "PresetOpenController.h"

namespace CycleQt {
namespace {

namespace Presentation = FileMenuPresentation;

bool supported(Presentation::Action action) {
    return action != Presentation::Action::LoadSample && action != Presentation::Action::LoadMultiSample
            && action != Presentation::Action::UnloadSample;
}

const char* objectName(Presentation::Action action) {
    switch (action) {
        case Presentation::Action::New:      return "newPresetAction";
        case Presentation::Action::Open:     return "openPresetAction";
        case Presentation::Action::Save:     return "savePresetAction";
        case Presentation::Action::SaveAs:   return "savePresetAsAction";
        case Presentation::Action::Revert:   return "revertPresetAction";
        case Presentation::Action::Exit:     return "exitPresetAction";
        default:                            return "";
    }
}

QString shortcut(const Presentation::Command& command) {
    if (command.key == 0) {
        return {};
    }
    const int key = QChar::fromLatin1(command.key).toUpper().unicode();
    const int modifiers = int(Qt::CTRL) | (command.shift ? int(Qt::SHIFT) : 0);
    return QKeySequence(modifiers | key).toString(QKeySequence::NativeText);
}

QVariantList originalRows() {
    QVariantList result;
    bool separator {};
    for (const auto action : Presentation::rows()) {
        if (!action) {
            separator = !result.isEmpty();
            continue;
        }
        if (!supported(*action)) {
            continue;
        }
        if (separator) {
            result.append(QVariantMap { { "action", -1 } });
            separator = false;
        }
        const auto& command = Presentation::command(*action);
        result.append(QVariantMap { { "action", static_cast<int>(*action) },
                { "objectName", QString::fromUtf8(objectName(*action)) },
                { "text", QString::fromUtf8(command.label) },
                { "description", QString::fromUtf8(command.description) },
                { "shortcutText", shortcut(command) } });
    }
    return result;
}

}

FileMenuModel::FileMenuModel(PresetSession& session, PresetOpenController& opener, PresetFileModel& files,
        QObject* parent) :
        QObject        (parent)
    ,   m_rows         (originalRows())
    ,   m_session      (session)
    ,   m_opener       (&opener)
    ,   m_files        (&files)
    ,   m_subscription (session.subscribe(*this)) {
    connect(&opener, &PresetOpenController::stateChanged, this, &FileMenuModel::refreshAvailability);
    connect(&opener, &QObject::destroyed, this, &FileMenuModel::refreshAvailability);
    connect(&files, &PresetFileModel::stateChanged, this, &FileMenuModel::refreshAvailability);
    connect(&files, &QObject::destroyed, this, &FileMenuModel::refreshAvailability);
    refreshAvailability();
}

FileMenuModel::~FileMenuModel() = default;

bool FileMenuModel::enabled(Presentation::Action action) const {
    if (!m_opener || !m_files || !m_accepting || m_busy || !supported(action)) {
        return false;
    }
    return action != Presentation::Action::Save || m_modified;
}

void FileMenuModel::refreshAvailability() {
    const bool accepting = m_opener && m_opener->acceptingRequests();
    const bool busy = !m_files || m_files->saving() || !m_files->formToken().isEmpty();
    const bool modified = m_session.modified();
    if (accepting == m_accepting && busy == m_busy && modified == m_modified && !m_enabledActions.isEmpty()) {
        return;
    }
    m_accepting = accepting;
    m_busy = busy;
    m_modified = modified;
    QVariantMap actions;
    for (const auto& command : Presentation::commands()) {
        actions.insert(QString::number(static_cast<int>(command.action)), enabled(command.action));
    }
    m_enabledActions = std::move(actions);
    Q_EMIT enabledActionsChanged();
}

void FileMenuModel::sessionChanged(unsigned) { refreshAvailability(); }

bool FileMenuModel::trigger(int value) {
    if (value < 0 || value >= int(Presentation::commands().size())) {
        return false;
    }
    const auto action = static_cast<Presentation::Action>(value);
    if (!enabled(action)) {
        return false;
    }
    const auto opener = m_opener;
    const auto files = m_files;
    // A delegated command may synchronously destroy this projection.
    switch (action) {
        case Presentation::Action::New:      return opener->requestNew();
        case Presentation::Action::Save:     return files->requestSave();
        case Presentation::Action::SaveAs:   return !files->requestSaveAs().isEmpty();
        case Presentation::Action::Revert:   return opener->requestRevert();
        case Presentation::Action::Exit:     return opener->requestClose();
        case Presentation::Action::Open:
            Q_EMIT openRequested();
            return true;
        default:
            return false;
    }
}

}
