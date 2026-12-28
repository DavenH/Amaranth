#include <algorithm>
#include <array>
#include <optional>
#include <utility>

#include <QMetaObject>
#include <QPointer>

#include <App/CycleEngineBootstrap.h>
#include <Curve/Mesh/Vertex.h>
#include <UI/Presentation/MorphPanelPresentation.h>

#include "MorphPanelModel.h"
#include "domain/MorphDragState.h"

namespace CycleQt {

namespace {
    constexpr std::array<int, 3> dimensions { Vertex::Time, Vertex::Red, Vertex::Blue };

    std::optional<juce::KeyPress> morphKey(int key, int modifiers) {
        static const std::array<std::pair<int, int>, 6> keyTranslations {{
            { Qt::Key_Home, juce::KeyPress::homeKey },
            { Qt::Key_End, juce::KeyPress::endKey },
            { Qt::Key_PageUp, juce::KeyPress::pageUpKey },
            { Qt::Key_PageDown, juce::KeyPress::pageDownKey },
            { Qt::Key_Left, juce::KeyPress::leftKey },
            { Qt::Key_Right, juce::KeyPress::rightKey }
        }};

        int nativeModifiers {};
        if (modifiers == Qt::ShiftModifier) {
            nativeModifiers = juce::ModifierKeys::shiftModifier;
      #if defined(Q_OS_MACOS)
        } else if (modifiers == Qt::MetaModifier) {
      #else
        } else if (modifiers == Qt::ControlModifier) {
      #endif
            nativeModifiers = juce::ModifierKeys::commandModifier;
        } else if (modifiers != Qt::NoModifier) {
            return std::nullopt;
        }
        for (const auto& translation : keyTranslations) {
            if (key == translation.first) {
                key = translation.second;
                break;
            }
        }
        return juce::KeyPress(key, juce::ModifierKeys(nativeModifiers), 0);
    }

    int dimension(int compact) {
        return compact >= 0 && compact < int(dimensions.size()) ? dimensions[static_cast<size_t>(compact)] : -1;
    }
}

MorphPanelModel::MorphPanelModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        QObject   (parent)
    ,   m_state   (engine.morphDocument().snapshot())
    ,   m_owner   (engine.morphDocument())
    ,   m_session (session) {
    setObjectName(QStringLiteral("morphPanelModel"));
    synchronizeSelection();
    m_subscription = m_session.subscribe(*this);
}

MorphPanelModel::~MorphPanelModel() {
    m_subscription.reset();
    if (const auto token = std::exchange(m_inputToken, 0); token != 0) {
        m_session.morphDrag().finish(token);
    }
}

qulonglong MorphPanelModel::beginDragToken(int axis) {
    if (axis < 0 || axis > 3) {
        return 0;
    }
    const QPointer<MorphPanelModel> alive(this);
    const int native = axis == 3 ? CycleMorphDocument::panDimension : dimension(axis);
    const auto token = m_session.morphDrag().begin(native, [alive](std::uint64_t accepted) {
        if (alive) {
            alive->m_inputToken = accepted;
        }
    });
    return alive && ownsDragToken(token) ? token : 0;
}

bool MorphPanelModel::ownsDragToken(qulonglong token) const {
    return token != 0 && token == m_inputToken && m_session.morphDrag().tokenCurrent(token);
}

bool MorphPanelModel::updateDrag(qulonglong token, double value) {
    if (!ownsDragToken(token)) {
        return false;
    }
    const auto native = m_session.morphDrag().dimension(token);
    if (!native) {
        return false;
    }
    const QPointer<MorphPanelModel> alive(this);
    if (*native == CycleMorphDocument::panDimension) {
        setPan(value);
    } else {
        const auto found = std::find(dimensions.begin(), dimensions.end(), *native);
        setPosition(int(found - dimensions.begin()), value);
    }
    return alive && ownsDragToken(token);
}

bool MorphPanelModel::finishDragToken(qulonglong token) {
    if (token == 0 || token != m_inputToken) {
        return false;
    }
    m_inputToken = 0;
    return m_session.morphDrag().finish(token);
}

void MorphPanelModel::morphGestureChanged() {
    if (!ownsDragToken(m_inputToken)) {
        m_inputToken = 0;
    }
    Q_EMIT valuesChanged();
}

QVariantList MorphPanelModel::depths() const {
    return { m_state.viewDepth[0], m_state.viewDepth[1], m_state.viewDepth[2] };
}

QVariantList MorphPanelModel::links() const {
    return { bool(m_state.linking[0]), bool(m_state.linking[1]), bool(m_state.linking[2]) };
}

QVariantList MorphPanelModel::ranges() const {
    return { bool(m_state.rangeEnabled[0]), bool(m_state.rangeEnabled[1]), bool(m_state.rangeEnabled[2]) };
}

int MorphPanelModel::primaryAxis() const {
    const auto found = std::find(dimensions.begin(), dimensions.end(), m_state.primaryAxis);
    return found != dimensions.end() ? int(found - dimensions.begin()) : -1;
}

void MorphPanelModel::setPosition(int axis, double value) {
    switch (axis) {
        case 0:
            m_session.setTime(value);
            break;
        case 1:
            m_session.setRed(value);
            break;
        case 2:
            m_session.setBlue(value);
            break;
        default:
            break;
    }
}

void MorphPanelModel::setDepth(int axis, double value) {
    if (const int native = dimension(axis); native >= 0) {
        m_owner.setDepth(native, static_cast<float>(value));
    }
}

void MorphPanelModel::setPrimaryAxis(int compact) {
    if (const int native = dimension(compact); native >= 0) {
        m_owner.setPrimaryDimension(native);
    }
}

void MorphPanelModel::toggleLinked(int compact) {
    if (const int native = dimension(compact); native >= 0) {
        m_owner.toggleLinked(native);
    }
}

void MorphPanelModel::toggleRange(int compact) {
    if (const int native = dimension(compact); native >= 0) {
        m_owner.toggleRangeEnabled(native);
    }
}

bool MorphPanelModel::handlePolicyKey(int key, int modifiers) {
    const auto translated = morphKey(key, modifiers);
    if (!translated) {
        return false;
    }
    const auto* shortcut = MorphPanelPresentation::policyShortcut(*translated);
    if (shortcut == nullptr) {
        return false;
    }
    if (shortcut->position) {
        const auto found = std::find(dimensions.begin(), dimensions.end(), shortcut->dimension);
        triggerPosition(int(found - dimensions.begin()), *shortcut->position);
    } else if (shortcut->togglesLink) {
        m_owner.toggleLinked(shortcut->dimension);
    } else {
        m_owner.setPrimaryDimension(shortcut->dimension);
    }
    return true;
}

bool MorphPanelModel::handleNavigationKey(int key, int modifiers, float waveformSpan) {
    const auto translated = morphKey(key, modifiers);
    if (!translated) {
        return false;
    }
    const auto* navigation = MorphPanelPresentation::navigationKey(*translated);
    if (navigation == nullptr) {
        return false;
    }
    const float position = navigation->position(m_owner.getValue(navigation->dimension), waveformSpan);
    const auto found = std::find(dimensions.begin(), dimensions.end(), navigation->dimension);
    const QPointer<MorphPanelModel> alive(this);
    triggerPosition(int(found - dimensions.begin()), position);
    if (alive && m_owner.getPrimaryDimension() == navigation->dimension) {
        Q_EMIT navigationProgressRequested(position);
    }
    return true;
}

void MorphPanelModel::triggerPosition(int axis, double value) {
    const int native = dimension(axis);
    if (native < 0 || juce::approximatelyEqual(m_state.values[std::size_t(axis)], value)) {
        return;
    }
    const QPointer<MorphPanelModel> alive(this);
    const bool enqueue = !std::exchange(m_controlPending[std::size_t(axis)], true);
    if (!m_session.acceptMorphControl(native, value)) {
        if (alive && enqueue) {
            m_controlPending[std::size_t(axis)] = false;
        }
        return;
    }
    if (alive && enqueue) {
        QMetaObject::invokeMethod(this, [this, axis, native] {
            m_controlPending[std::size_t(axis)] = false;
            const juce::WeakReference<CycleMorphDocument> owner(&m_owner);
            const auto receipt = m_owner.completeControlValue(native);
            // Completion can retire the projection; the accepted owner delivery survives.
            if (receipt && owner != nullptr) {
                owner->deliverLivePosition(native, float(receipt->value(native)));
            }
        }, Qt::QueuedConnection);
    }
}

void MorphPanelModel::setPan(double value) {
    m_owner.setPan(value);
}

QString MorphPanelModel::describe(int axis, double value) const {
    return QString::fromUtf8(MorphPanelPresentation::description(axis, value).toRawUTF8());
}

bool MorphPanelModel::synchronizeSelection() {
    QVariantList corners;
    int selected = -1;
    if (const auto cube = m_session.selectedCube()) {
        corners.reserve(int(cube->corners.size()));
        for (const auto& corner : cube->corners) {
            corners.append(QVariant::fromValue(QVariantList { corner.time, corner.red, corner.blue }));
        }
        selected = cube->selectedCorner;
    }
    const bool changed = corners != m_cubeCorners || selected != m_selectedCorner;
    m_cubeCorners = std::move(corners);
    m_selectedCorner = selected;
    return changed;
}

void MorphPanelModel::vertexInspectorChanged() {
    if (synchronizeSelection()) {
        Q_EMIT selectionChanged();
    }
}

void MorphPanelModel::morphControlChanged() {
    sessionChanged(0);
}

void MorphPanelModel::sessionChanged(unsigned changes) {
    const auto next = m_owner.snapshot();
    const bool document = (changes & PresetSession::DocumentChanged) != 0;
    const bool morph = document || next.values != m_state.values || next.viewDepth != m_state.viewDepth
            || next.insertDepth != m_state.insertDepth;
    const bool policy = document || next.primaryAxis != m_state.primaryAxis || next.linking != m_state.linking
            || next.rangeEnabled != m_state.rangeEnabled;
    m_state = next;
    bool selection = false;
    if ((changes & (PresetSession::DocumentChanged | PresetSession::SelectionChanged | PresetSession::GeometryChanged)) != 0) {
        selection = synchronizeSelection() || document || (changes & PresetSession::SelectionChanged) != 0;
    }

    const QPointer<MorphPanelModel> alive(this);
    if (morph) {
        Q_EMIT morphChanged();
    }
    if (alive && policy) {
        Q_EMIT policyChanged();
    }
    if (alive && selection) {
        Q_EMIT selectionChanged();
    }
}

}
