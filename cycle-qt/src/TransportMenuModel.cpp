#include <utility>

#include <QKeySequence>
#include <QStringList>

#include "TransportMenuModel.h"
#include "PlaybackModel.h"
#include "PresetBrowserModel.h"

namespace CycleQt {
namespace {

namespace Presentation = TransportMenuPresentation;

int nativeKey(Presentation::Key key) {
    switch (key) {
        case Presentation::Key::None:        return 0;
        case Presentation::Key::Space:       return Qt::Key_Space;
        case Presentation::Key::Return:      return Qt::Key_Return;
        case Presentation::Key::Home:        return Qt::Key_Home;
        case Presentation::Key::End:         return Qt::Key_End;
        case Presentation::Key::Rewind:      return Qt::Key_MediaPrevious;
        case Presentation::Key::FastForward: return Qt::Key_MediaNext;
        case Presentation::Key::P:           return Qt::Key_P;
    }
    return 0;
}

QVariantList commandKeys(const Presentation::Command& command) {
    QVariantList result;
    for (int index = 0; index < command.keyCount; ++index) {
        result.append(nativeKey(command.keys[static_cast<std::size_t>(index)]));
    }
    return result;
}

QVariantList originalRows() {
    QVariantList result;
    for (const auto action : Presentation::rows()) {
        if (!action) {
            result.append(QVariantMap { { "action", -1 }, { "text", QString() }, { "description", QString() },
                    { "shortcutText", QString() }, { "keys", QVariantList() } });
            continue;
        }
        const auto& command = Presentation::command(*action);
        const auto keys = commandKeys(command);
        QStringList shortcuts;
        for (const auto& key : keys) {
            shortcuts.append(QKeySequence(key.toInt()).toString(QKeySequence::NativeText));
        }
        result.append(QVariantMap { { "action", static_cast<int>(*action) },
                { "text", QString::fromUtf8(command.label) }, { "description", QString::fromUtf8(command.description) },
                { "shortcutText", shortcuts.join(QStringLiteral(", ")) }, { "keys", keys } });
    }
    return result;
}

}

TransportMenuModel::TransportMenuModel(PlaybackModel& playback, PresetBrowserModel& browser, QObject* parent) :
        QObject    (parent)
    ,   m_rows     (originalRows())
    ,   m_playback (&playback)
    ,   m_browser  (&browser) {
    connect(&playback, &PlaybackModel::changed, this, &TransportMenuModel::refreshAvailability);
    connect(&playback, &QObject::destroyed, this, &TransportMenuModel::refreshAvailability);
    connect(&browser, &QObject::destroyed, this, &TransportMenuModel::refreshAvailability);
    refreshAvailability();
}

bool TransportMenuModel::enabled(Presentation::Action action) const {
    switch (action) {
        case Presentation::Action::TogglePlayback:
        case Presentation::Action::Start:
        case Presentation::Action::End:
            return m_playback && m_playback->available();
        case Presentation::Action::PreviousPreset:
        case Presentation::Action::NextPreset:
        case Presentation::Action::PresetBrowser:
            return m_browser != nullptr;
    }
    return false;
}

void TransportMenuModel::refreshAvailability() {
    const bool playback = enabled(Presentation::Action::TogglePlayback);
    const bool browser = enabled(Presentation::Action::PresetBrowser);
    if (playback == m_playbackAvailable && browser == m_browserAvailable && !m_enabledActions.isEmpty()) {
        return;
    }
    m_playbackAvailable = playback;
    m_browserAvailable = browser;
    QVariantMap actions;
    for (const auto& command : Presentation::commands()) {
        actions.insert(QString::number(static_cast<int>(command.action)), enabled(command.action));
    }
    m_enabledActions = std::move(actions);
    Q_EMIT enabledActionsChanged();
}

bool TransportMenuModel::trigger(int value) {
    if (value < 0 || value >= int(Presentation::commands().size())) {
        return false;
    }
    const auto action = static_cast<Presentation::Action>(value);
    if (!enabled(action)) {
        return false;
    }
    const auto playback = m_playback;
    const auto browser = m_browser;
    switch (action) {
        case Presentation::Action::TogglePlayback:
            playback->togglePlayback();
            break;
        case Presentation::Action::Start:
            playback->rewind();
            break;
        case Presentation::Action::End:
            playback->toEnd();
            break;
        case Presentation::Action::PreviousPreset:
            browser->previous();
            break;
        case Presentation::Action::NextPreset:
            browser->next();
            break;
        case Presentation::Action::PresetBrowser:
            Q_EMIT browserRequested();
            break;
    }
    // The command was handled even if existing catalog navigation had no row.
    // Delegation may synchronously destroy this model; do not read it again.
    return true;
}

bool TransportMenuModel::handleKey(int key, int modifiers) {
    if (key == Qt::Key_Enter) {
        key = Qt::Key_Return;
    }
    if (key == Qt::Key_Return && modifiers == Qt::KeypadModifier) {
        modifiers = Qt::NoModifier;
    }
    if (modifiers != Qt::NoModifier) {
        return false;
    }
    for (const auto& command : Presentation::commands()) {
        for (int index = 0; index < command.keyCount; ++index) {
            if (nativeKey(command.keys[static_cast<std::size_t>(index)]) == key) {
                return trigger(static_cast<int>(command.action));
            }
        }
    }
    return false;
}

}
