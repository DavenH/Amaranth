#include <QMetaObject>
#include <QPointer>
#include <QVariantMap>

#include <UI/Presentation/VertexPropertiesPresentation.h>

#include "VertexPropertiesModel.h"
#include "domain/VertexPropertiesEditor.h"

namespace CycleQt {

VertexPropertiesModel::VertexPropertiesModel(PresetSession& session, QObject* parent) :
        QObject  (parent)
    ,   m_editor (session.vertexProperties()) {
    setObjectName(QStringLiteral("vertexPropertiesModel"));
    m_subscription = session.subscribe(*this);
    publish();
}

VertexPropertiesModel::~VertexPropertiesModel() {
    m_subscription.reset();
    if (ownsInput(m_inputToken)) {
        const auto token = m_inputToken;
        m_inputToken = 0;
        m_editor.cancel(token);
    }
    m_editor.flushPending();
}

qulonglong VertexPropertiesModel::beginEditToken(int dimension) {
    QPointer<VertexPropertiesModel> alive(this);
    const auto token = m_editor.begin(dimension, [alive](std::uint64_t accepted) {
        if (alive) {
            alive->m_inputToken = accepted;
        }
    });
    if (!alive) {
        return 0;
    }
    publish();
    return alive && ownsInput(token) ? token : 0;
}

bool VertexPropertiesModel::updateValue(qulonglong token, double value) {
    if (!ownsInput(token)) {
        return false;
    }
    QPointer<VertexPropertiesModel> alive(this);
    const bool accepted = m_editor.update(token, value);
    if (alive) {
        publish();
    }
    return accepted;
}

bool VertexPropertiesModel::finish(std::uint64_t token, bool cancel) {
    if (!ownsInput(token)) {
        return false;
    }
    m_inputToken = 0;
    QPointer<VertexPropertiesModel> alive(this);
    const bool accepted = cancel ? m_editor.cancel(token) : m_editor.finish(token);
    if (alive) {
        publish();
    }
    return accepted;
}

bool VertexPropertiesModel::commitEdit(qulonglong token) {
    return finish(token, false);
}

bool VertexPropertiesModel::cancelEdit(qulonglong token) {
    return finish(token, true);
}

bool VertexPropertiesModel::setDiscreteValue(int dimension, double value, bool wheel) {
    QPointer<VertexPropertiesModel> alive(this);
    const bool accepted = m_editor.setDiscrete(dimension, value, wheel);
    if (alive) {
        publish();
    }
    return accepted;
}

QString VertexPropertiesModel::describe(int dimension, double value) const {
    if (!juce::isPositiveAndBelow(dimension, Vertex::numElements)) {
        return {};
    }
    const auto& row = VertexPropertiesPresentation::row(dimension);
    const auto caption = m_specs[dimension].toMap().value(QStringLiteral("caption")).toString();
    return caption + QStringLiteral(": ") + QString::number(value, 'f', 3) + QStringLiteral(" - ")
            + QString::fromStdString(row.help.toStdString());
}

bool VertexPropertiesModel::ownsInput(std::uint64_t token) const {
    if (token == 0 || token != m_inputToken) {
        return false;
    }
    const auto state = m_editor.product();
    return state.editing && state.gestureToken == token;
}

void VertexPropertiesModel::queuePending() {
    if (m_flushQueued) {
        return;
    }
    m_flushQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_flushQueued = false;
        QPointer<VertexPropertiesModel> alive(this);
        m_editor.flushPending();
        if (alive) {
            publish();
        }
    }, Qt::QueuedConnection);
}

void VertexPropertiesModel::publish() {
    const auto state = m_editor.product();
    m_valid = state.valid;
    m_editing = state.editing;
    m_gestureToken = state.gestureToken;
    if (!state.editing || state.gestureToken != m_inputToken) {
        m_inputToken = 0;
    }
    m_values.clear();
    m_specs.clear();
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        const auto& row = VertexPropertiesPresentation::row(dimension);
        const auto& current = state.rows[static_cast<std::size_t>(dimension)];
        m_values.append(state.values[static_cast<std::size_t>(dimension)]);
        m_specs.append(QVariantMap {
            { "caption", QString::fromStdString(current.caption.toStdString()) },
            { "applicable", current.applicable },
            { "minimum", row.minimum },
            { "maximum", row.maximum },
            { "keyboardStep", row.keyboardStep }
        });
    }
    if (state.pending) {
        queuePending();
    }
    Q_EMIT valuesChanged();
}

void VertexPropertiesModel::sessionChanged(unsigned) {
    publish();
}

void VertexPropertiesModel::vertexInspectorChanged() {
    publish();
}

}
