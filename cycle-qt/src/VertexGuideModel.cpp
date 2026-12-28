#include <utility>

#include <QMetaObject>
#include <QPointer>
#include <QColor>

#include <UI/Presentation/PopupMenuPresentation.h>
#include <UI/Presentation/VertexPropertiesPresentation.h>

#include "VertexGuideModel.h"
#include "domain/VertexGuideEdits.h"

namespace CycleQt {
namespace {

std::uint64_t decode(const QString& token) {
    bool valid = false;
    const auto result = token.toULongLong(&valid);
    return valid ? result : 0;
}

}

VertexGuideModel::VertexGuideModel(PresetSession& session, QObject* parent) :
        QObject  (parent)
    ,   m_editor (session.vertexGuides()) {
    setObjectName(QStringLiteral("vertexGuideModel"));
    m_subscription = session.subscribe(*this);
    publish();
}

VertexGuideModel::~VertexGuideModel() {
    m_subscription.reset();
    if (ownsInput(m_inputToken)) {
        const auto token = std::exchange(m_inputToken, 0);
        m_editor.cancelGain(token);
    }
    m_editor.closeMenu(std::exchange(m_menuToken, 0));
    m_editor.flushPending();
}

QVariantMap VertexGuideModel::openMenu(int dimension, int standardHeight) {
    QPointer<VertexGuideModel> alive(this);
    const auto menu = m_editor.openMenu(dimension);
    if (!alive || menu.token == 0) {
        return {};
    }
    m_menuToken = menu.token;
    const juce::Font font { juce::FontOptions(17.f) };
    juce::LookAndFeel_V2 style;
    QVariantList rows;
    for (std::size_t index = 0; index < menu.labels.size(); ++index) {
        const auto& label = menu.labels[index];
        const auto size = PopupMenuPresentation::idealSize(label, false, standardHeight, font);
        rows.append(QVariantMap {
            { "text", QString::fromStdString(label.toStdString()) }, { "index", int(index) },
            { "width", size.x }, { "height", size.y }
        });
    }
    return { { "token", QString::number(menu.token) }, { "currentIndex", menu.currentIndex },
             { "rows", rows }, { "border", style.getPopupMenuBorderSize() } };
}

bool VertexGuideModel::choose(const QString& token, int index) {
    const auto captured = decode(token);
    if (captured == 0 || captured != m_menuToken) {
        return false;
    }
    m_menuToken = 0;
    QPointer<VertexGuideModel> alive(this);
    const bool accepted = m_editor.choose(captured, index);
    if (alive) {
        publish();
    }
    return accepted;
}

bool VertexGuideModel::closeMenu(const QString& token) {
    const auto captured = decode(token);
    if (captured == 0 || captured != m_menuToken) {
        return false;
    }
    m_menuToken = 0;
    return m_editor.closeMenu(captured);
}

qulonglong VertexGuideModel::beginGainToken(int dimension) {
    QPointer<VertexGuideModel> alive(this);
    const auto token = m_editor.beginGain(dimension, [alive](std::uint64_t accepted) {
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

bool VertexGuideModel::updateGain(qulonglong token, double value) {
    if (!ownsInput(token)) {
        return false;
    }
    QPointer<VertexGuideModel> alive(this);
    const bool accepted = m_editor.updateGain(token, value);
    if (alive) {
        publish();
    }
    return accepted;
}

bool VertexGuideModel::finish(std::uint64_t token, bool cancel) {
    if (!ownsInput(token)) {
        return false;
    }
    m_inputToken = 0;
    QPointer<VertexGuideModel> alive(this);
    const bool accepted = cancel ? m_editor.cancelGain(token) : m_editor.finishGain(token);
    if (alive) {
        publish();
    }
    return accepted;
}

bool VertexGuideModel::finishGain(qulonglong token) { return finish(token, false); }
bool VertexGuideModel::cancelGain(qulonglong token) { return finish(token, true); }

bool VertexGuideModel::setDiscreteGain(int dimension, double value, bool wheel) {
    QPointer<VertexGuideModel> alive(this);
    const bool accepted = m_editor.setDiscreteGain(dimension, value, wheel);
    if (alive) {
        publish();
    }
    return accepted;
}

QString VertexGuideModel::describeGain(int dimension, double value, bool withHint) const {
    if (!juce::isPositiveAndBelow(dimension, Vertex::numElements)) {
        return {};
    }
    const auto text = VertexPropertiesPresentation::gainText(value, true);
    return QString::fromStdString((withHint ? text + " - " + VertexPropertiesPresentation::guideControl().help : text)
            .toStdString());
}

bool VertexGuideModel::ownsInput(std::uint64_t token) const {
    if (token == 0 || token != m_inputToken) {
        return false;
    }
    const auto state = m_editor.product();
    return state.editing && state.gestureToken == token;
}

void VertexGuideModel::queuePending() {
    if (m_flushQueued) {
        return;
    }
    m_flushQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_flushQueued = false;
        QPointer<VertexGuideModel> alive(this);
        m_editor.flushPending();
        if (alive) {
            publish();
        }
    }, Qt::QueuedConnection);
}

void VertexGuideModel::publish() {
    const auto state = m_editor.product();
    const auto& style = VertexPropertiesPresentation::guideControl();
    const auto retiredMenu = m_menuToken != 0 && m_menuToken != state.menuToken
            ? std::exchange(m_menuToken, 0) : 0;
    m_editing = state.editing;
    m_valid = state.valid;
    m_gestureToken = state.gestureToken;
    if (!state.editing || state.gestureToken != m_inputToken) {
        m_inputToken = 0;
    }
    m_gains.clear();
    m_specs.clear();
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        const auto slot = static_cast<std::size_t>(dimension);
        m_gains.append(state.gains[slot]);
        m_specs.append(QVariantMap {
            { "applicable", state.applicable[slot] },
            { "text", state.channels[slot] < 0 ? QStringLiteral(" ") : QString::number(state.channels[slot] + 1) },
            { "help", state.dimensionNames.size() == Vertex::numElements ? QString::fromStdString(
                    VertexPropertiesPresentation::guideHelp(dimension, state.dimensionNames).toStdString()) : QString() },
            { "reset", style.reset }, { "colour", QColor::fromRgba(style.colour.getARGB()) },
            { "drawValueText", style.drawValueText }, { "indexed", style.indexed }, { "compact", style.compact }
        });
    }
    m_componentCaption = QString::fromStdString(VertexPropertiesPresentation::componentCaption(state.applicable[Vertex::Time])
            .toStdString());
    if (state.pending) {
        queuePending();
    }
    QPointer<VertexGuideModel> alive(this);
    Q_EMIT valuesChanged();
    if (alive && retiredMenu != 0) {
        Q_EMIT menuInvalidated(QString::number(retiredMenu));
    }
}

void VertexGuideModel::sessionChanged(unsigned) {
    publish();
}

void VertexGuideModel::vertexInspectorChanged() {
    publish();
}

}
