#include <QKeySequence>
#include <QStringList>

#include "EditMenuModel.h"
#include "PresetViewModel.h"

namespace CycleQt {
namespace {

namespace Presentation = EditMenuPresentation;

int nativeKey(Presentation::Key key) {
    switch (key) {
        case Presentation::Key::None:      return 0;
        case Presentation::Key::Z:         return Qt::Key_Z;
        case Presentation::Key::Delete:    return Qt::Key_Delete;
        case Presentation::Key::Backspace: return Qt::Key_Backspace;
        case Presentation::Key::E:         return Qt::Key_E;
    }
    return 0;
}

QVariantMap commandRow(Presentation::Action action) {
    const auto& command = Presentation::command(action);
    const int modifiers = (command.command ? int(Qt::CTRL) : 0) | (command.shift ? int(Qt::SHIFT) : 0);
    QStringList shortcuts;
    for (int index = 0; index < command.keyCount; ++index) {
        shortcuts.append(QKeySequence(modifiers | nativeKey(command.keys[static_cast<std::size_t>(index)]))
                .toString(QKeySequence::NativeText));
    }
    const auto name = action == Presentation::Action::Undo ? QStringLiteral("undoEditAction")
            : action == Presentation::Action::Redo ? QStringLiteral("redoEditAction")
            : action == Presentation::Action::Settings ? QStringLiteral("settingsEditAction")
            : action == Presentation::Action::ExtrudeSelected ? QStringLiteral("extrudeSelectedAction")
                                                            : QStringLiteral("eraseSelectedAction");
    return { { "action", static_cast<int>(action) }, { "objectName", name },
             { "text", QString::fromUtf8(command.label) },
             { "description", QString::fromUtf8(command.description) },
             { "shortcutText", shortcuts.join(QStringLiteral(", ")) } };
}

QVariantList originalRows() {
    QVariantList result;
    bool separator {};
    for (const auto action : Presentation::rows()) {
        if (!action) {
            separator = !result.isEmpty();
            continue;
        }
        if (separator) {
            result.append(QVariantMap { { "action", -1 } });
            separator = false;
        }
        result.append(commandRow(*action));
    }
    return result;
}

QString historyLabel(Presentation::Action action, bool available, const QString& description) {
    return QString::fromStdString(Presentation::historyLabel(action, available, description.toStdString()));
}

}

EditMenuModel::EditMenuModel(PresetViewModel& preset, QObject* parent) :
        QObject  (parent)
    ,   m_rows   (originalRows())
    ,   m_preset (&preset) {
    connect(&preset, &PresetViewModel::editStateChanged, this, &EditMenuModel::refresh);
    connect(&preset, &PresetViewModel::selectedCommandAvailabilityChanged, this, &EditMenuModel::refresh);
    connect(&preset, &QObject::destroyed, this, &EditMenuModel::refresh);
    refresh();
}

void EditMenuModel::captureOpening() {
    for (const auto kind : selectedCommandKinds) {
        m_openingSelected[selectedCommandIndex(kind)] = m_preset
                ? std::optional<SelectedCommand>(m_preset->captureSelectedCommand(kind)) : std::nullopt;
    }
    refresh();
}

void EditMenuModel::refresh() {
    const bool canUndo = m_preset && m_preset->canUndo();
    const bool canRedo = m_preset && m_preset->canRedo();
    const bool canSettings = m_preset != nullptr;
    std::array<bool, selectedCommandKinds.size()> canSelected {};
    for (const auto kind : selectedCommandKinds) {
        const auto index = selectedCommandIndex(kind);
        const auto command = m_openingSelected[index];
        canSelected[index] = m_preset && command && command->available && command->available();
    }
    const QString undo = m_preset ? m_preset->undoDescription() : QString();
    const QString redo = m_preset ? m_preset->redoDescription() : QString();
    if (canUndo == m_canUndo && canRedo == m_canRedo && canSelected == m_canSelected && canSettings == m_canSettings
            && undo == m_undoDescription && redo == m_redoDescription && !m_enabledActions.isEmpty()) {
        return;
    }
    m_canUndo = canUndo;
    m_canRedo = canRedo;
    m_canSelected = canSelected;
    m_canSettings = canSettings;
    m_undoDescription = undo;
    m_redoDescription = redo;
    const auto undoKey = QString::number(int(Presentation::Action::Undo));
    const auto redoKey = QString::number(int(Presentation::Action::Redo));
    const auto eraseKey = QString::number(int(Presentation::Action::EraseSelected));
    const auto extrudeKey = QString::number(int(Presentation::Action::ExtrudeSelected));
    const auto settingsKey = QString::number(int(Presentation::Action::Settings));
    m_enabledActions = {
        { undoKey, canUndo }, { redoKey, canRedo },
        { eraseKey, canSelected[selectedCommandIndex(SelectedCommandKind::Erase)] },
        { extrudeKey, canSelected[selectedCommandIndex(SelectedCommandKind::Extrude)] },
        { settingsKey, canSettings }
    };
    m_actionTexts = { { undoKey, historyLabel(Presentation::Action::Undo, canUndo, undo) },
                     { redoKey, historyLabel(Presentation::Action::Redo, canRedo, redo) },
                     { eraseKey, QString::fromUtf8(Presentation::command(Presentation::Action::EraseSelected).label) },
                     { extrudeKey, QString::fromUtf8(Presentation::command(Presentation::Action::ExtrudeSelected).label) },
                     { settingsKey, QString::fromUtf8(Presentation::command(Presentation::Action::Settings).label) } };
    Q_EMIT changed();
}

bool EditMenuModel::trigger(int value) {
    const auto preset = m_preset;
    if (!preset) {
        return false;
    }
    if (value == int(Presentation::Action::Settings)) {
        Q_EMIT settingsRequested();
        return true;
    }
    if (value == int(Presentation::Action::EraseSelected) || value == int(Presentation::Action::ExtrudeSelected)) {
        const auto kind = value == int(Presentation::Action::EraseSelected)
                ? SelectedCommandKind::Erase : SelectedCommandKind::Extrude;
        const auto command = m_openingSelected[selectedCommandIndex(kind)];
        return command && command->available && command->perform && command->available() && command->perform();
    }
    // Replay may synchronously destroy this projection; keep only the weak owner.
    if (value == int(Presentation::Action::Undo)) {
        return preset->canUndo() && preset->undo();
    }
    if (value == int(Presentation::Action::Redo)) {
        return preset->canRedo() && preset->redo();
    }
    return false;
}

}
