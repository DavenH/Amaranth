#include <utility>

#include "AuthoredSourceIntent.h"

namespace CycleQt {

AuthoredSourceIntent::AuthoredSourceIntent(const CycleMorphDocument::Snapshot& morph) : m_morph(morph) {
}

void AuthoredSourceIntent::restored(const CycleMorphDocument::Snapshot& morph) {
    m_morph = morph;
    m_pending = {};
    m_projectionPending = true;
}

void AuthoredSourceIntent::morphChanged(const CycleMorphDocument::Snapshot& morph) {
    if (morph.primaryPositionChangedFrom(m_morph)) {
        m_pending = { Seed::PrimaryPosition, Projection::PrimaryPosition };
        m_projectionPending = true;
    } else if (morph.primaryAxis != m_morph.primaryAxis || morph.values[0] != m_morph.values[0]
            || morph.values[1] != m_morph.values[1] || morph.values[2] != m_morph.values[2]) {
        sourceChanged();
    }
    m_morph = morph;
}

void AuthoredSourceIntent::playbackPositionPublished() {
    // Settlement must not replace a queued binding/source decision. With no
    // such decision, even an unchanged transport coordinate needs the original
    // primary-position cross-section using the coordinator's established seeds.
    if (!m_projectionPending) {
        m_pending = { Seed::PrimaryPosition, Projection::PrimaryPosition };
        m_projectionPending = true;
    }
}

void AuthoredSourceIntent::layerSelected() {
    m_pending = { Seed::LayerSelection, Projection::LayerSelection };
    m_projectionPending = true;
}

void AuthoredSourceIntent::sourceChanged() {
    m_pending.projection = Projection::CrossSection;
    m_pending.established.reset();
    m_projectionPending = true;
}

void AuthoredSourceIntent::effectiveBindingChanged() {
    m_pending.projection = Projection::EffectiveBinding;
    m_pending.established.reset();
    m_projectionPending = true;
}

void AuthoredSourceIntent::processingStageChanged(EstablishedState state) {
    if (m_projectionPending && m_pending.projection != Projection::EstablishedState) {
        return;
    }
    m_pending = { Seed::None, Projection::EstablishedState, state };
    m_projectionPending = true;
}

AuthoredSourceIntent::Pending AuthoredSourceIntent::take() {
    m_projectionPending = false;
    return std::exchange(m_pending, Pending {});
}

}
