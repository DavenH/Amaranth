#include <utility>

#include <QPointer>

#include <App/CycleEngineBootstrap.h>

#include "TimeSurfaceColourMenuModel.h"

namespace CycleQt {
namespace {

const char* groupObjectName(TimeSurfaceStyles::Group group) {
    switch (group) {
        case TimeSurfaceStyles::Group::Experimental: return "timeSurfaceExperimentalMenu";
        case TimeSurfaceStyles::Group::Legacy:       return "timeSurfaceLegacyMenu";
        case TimeSurfaceStyles::Group::Canonical:    return "";
    }
    return "";
}

QVariantList groupRows(TimeSurfaceStyles::Group group) {
    QVariantList result;
    for (const auto& entry : TimeSurfaceStyles::entries) {
        if (entry.group == group) {
            result.append(QVariantMap { { "style", static_cast<int>(entry.style) },
                    { "text", QString::fromUtf8(entry.label) },
                    { "objectName", QStringLiteral("timeSurfaceStyle_") + QString::fromUtf8(entry.id) } });
        }
    }
    return result;
}

QVariantList originalRows() {
    QVariantList result;
    bool nested {};
    for (const auto& group : TimeSurfaceStyles::groups()) {
        const auto rows = groupRows(group.group);
        if (group.label == nullptr) {
            result.append(rows);
        } else {
            if (!std::exchange(nested, true)) {
                result.append(QVariantMap { { "separator", true } });
            }
            result.append(QVariantMap { { "submenu", true }, { "text", QString::fromUtf8(group.label) },
                    { "objectName", QString::fromUtf8(groupObjectName(group.group)) }, { "rows", rows } });
        }
    }
    return result;
}

}

TimeSurfaceColourMenuModel::TimeSurfaceColourMenuModel(
        CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QObject        (parent)
    ,   m_rows         (originalRows())
    ,   m_view         (engine.repository())
    ,   m_session      (session)
    ,   m_subscription (session.subscribe(*this)) {
    refresh();
}

TimeSurfaceColourMenuModel::~TimeSurfaceColourMenuModel() = default;

bool TimeSurfaceColourMenuModel::openingValid() const {
    return m_openingContext && m_session.isCurrentFileContext(*m_openingContext);
}

void TimeSurfaceColourMenuModel::captureOpening() {
    m_openingContext = m_session.captureFileContext();
    refresh();
}

void TimeSurfaceColourMenuModel::refresh() {
    const int style = static_cast<int>(m_view.timeSurfaceStyle());
    const bool styleChanged = style != m_style || m_checkedActions.isEmpty();
    const bool valid = openingValid();
    const bool validityChanged = std::exchange(m_publishedOpeningValid, valid) != valid;
    if (styleChanged) {
        m_style = style;
        QVariantMap checked;
        for (const auto& entry : TimeSurfaceStyles::entries) {
            const auto key = QString::number(static_cast<int>(entry.style));
            checked.insert(key, static_cast<int>(entry.style) == style);
        }
        m_checkedActions = std::move(checked);
    }
    const QPointer<TimeSurfaceColourMenuModel> alive(this);
    if (styleChanged) {
        Q_EMIT checkedActionsChanged();
    }
    if (alive && validityChanged) {
        Q_EMIT openingValidChanged();
    }
}

void TimeSurfaceColourMenuModel::sessionChanged(unsigned) { refresh(); }

bool TimeSurfaceColourMenuModel::trigger(int style) {
    const auto context = m_openingContext;
    if (!context || !m_session.isCurrentFileContext(*context) || !m_view.selectTimeSurfaceStyle(style)) {
        return false;
    }
    m_session.markModified();
    // A valid repeated choice is still an original no-undo persistent edit.
    // Publication may destroy this projection; do not access it again.
    return true;
}

}
