#pragma once

#include <array>
#include <optional>

#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <UI/Presentation/EditMenuPresentation.h>

#include "domain/SelectedCommand.h"

namespace CycleQt {

class PresetViewModel;

// Original presentation facts; the existing preset owner admits and replays edits.
class EditMenuModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(QVariantList rows READ rows CONSTANT)
    Q_PROPERTY(QVariantMap enabledActions READ enabledActions NOTIFY changed)
    Q_PROPERTY(QVariantMap actionTexts READ actionTexts NOTIFY changed)

public:
    explicit EditMenuModel(PresetViewModel& preset, QObject* parent = nullptr);

    QString title() const { return QString::fromUtf8(EditMenuPresentation::title); }
    QVariantList rows() const { return m_rows; }
    QVariantMap enabledActions() const { return m_enabledActions; }
    QVariantMap actionTexts() const { return m_actionTexts; }
    Q_INVOKABLE void captureOpening();
    Q_INVOKABLE bool trigger(int value);

Q_SIGNALS:
    void changed();
    void settingsRequested();

private:
    void refresh();

    const QVariantList m_rows;
    QVariantMap m_enabledActions;
    QVariantMap m_actionTexts;
    bool m_canUndo {};
    bool m_canRedo {};
    std::array<bool, selectedCommandKinds.size()> m_canSelected {};
    bool m_canSettings {};
    QString m_undoDescription;
    QString m_redoDescription;
    std::array<std::optional<SelectedCommand>, selectedCommandKinds.size()> m_openingSelected;
    QPointer<PresetViewModel> m_preset;
};

}
