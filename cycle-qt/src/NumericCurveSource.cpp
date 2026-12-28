#include <utility>

#include <QPointer>
#include <QThread>

#include "NumericCurveSource.h"

namespace CycleQt {

bool CurveStyle::operator==(const CurveStyle& other) const {
    return bipolar == other.bipolar && above == other.above && below == other.below
            && inactiveAlpha == other.inactiveAlpha;
}

bool CurveLayer::operator==(const CurveLayer& other) const {
    const bool sameSection = section.has_value() == other.section.has_value()
            && (!section || (section->start == other.section->start && section->size == other.section->size));
    return samples == other.samples && fillAlpha == other.fillAlpha && sameSection
                && style == other.style && segments == other.segments;
}

bool AxisTextStyle::operator==(const AxisTextStyle& other) const {
    return height == other.height && bottomOffset == other.bottomOffset
                && brightness == other.brightness && topOffset == other.topOffset;
}

bool NumericAxis::operator==(const NumericAxis& other) const {
    return extent == other.extent && format == other.format && visibleDomain == other.visibleDomain
                && text == other.text && multiplier == other.multiplier;
}

bool CurveMetadata::operator==(const CurveMetadata& other) const {
    return xAxis == other.xAxis && horizontalGrid == other.horizontalGrid && verticalView == other.verticalView;
}

bool CurveGuideTagPublication::operator==(const CurveGuideTagPublication& other) const {
    return prepared == other.prepared && rawPointSize == other.rawPointSize;
}

NumericCurveSource::NumericCurveSource(CurveViewportPresentation presentation, QObject* parent) :
        QObject        (parent)
    ,   m_presentation (std::move(presentation))
    ,   m_layers       ({ { nullptr, nullptr, std::nullopt, primaryStyle() } }) {
}

CurveStyle NumericCurveSource::primaryStyle() const {
    return { m_presentation.bipolar, m_presentation.colourA.withAlpha(1.f),
             m_presentation.colourB.withAlpha(1.f), 0.55f };
}

void NumericCurveSource::publish(std::shared_ptr<const WaveformSnapshot> curve, CurveState state,
                                 std::optional<CurveGuideTagPublication> tags) {
    notify(install(std::move(curve), state, std::move(tags)));
}

void NumericCurveSource::publishLayers(std::vector<CurveLayer> layers, CurveState state, CurveMetadata metadata,
                                      std::optional<CurveGuideTagPublication> tags) {
    notify(installLayers(std::move(layers), state, std::move(metadata), std::move(tags)));
}

void NumericCurveSource::publishState(CurveState state, std::optional<CurveGuideTagPublication> tags) {
    notify(installState(state, std::move(tags)));
}

NumericCurveSource::Changes NumericCurveSource::install(std::shared_ptr<const WaveformSnapshot> curve,
        CurveState state, std::optional<CurveGuideTagPublication> tags) {
    return installLayers({ { std::move(curve), nullptr, std::nullopt, primaryStyle() } }, state, {}, std::move(tags));
}

NumericCurveSource::Changes NumericCurveSource::installLayers(std::vector<CurveLayer> layers, CurveState state,
        CurveMetadata metadata, std::optional<CurveGuideTagPublication> tags) {
    Q_ASSERT(QThread::currentThread() == thread());
    if (layers.empty()) {
        layers.push_back({ nullptr, nullptr, std::nullopt, primaryStyle() });
    }
    const bool metadataChanged = !(m_metadata == metadata);
    const bool numericChanged = !(m_layers == layers) || m_state.active != state.active
            || m_state.drawScales != state.drawScales || metadataChanged;
    const bool tagsChanged = updateCurveGuideTags(std::move(tags));
    if (numericChanged) {
        m_layers = std::move(layers);
        m_state = state;
        m_metadata = std::move(metadata);
        m_metadataRevision += metadataChanged ? 1 : 0;
        ++m_generation;
    }
    return recordChanges(numericChanged, tagsChanged);
}

NumericCurveSource::Changes NumericCurveSource::installState(CurveState state,
        std::optional<CurveGuideTagPublication> tags) {
    Q_ASSERT(QThread::currentThread() == thread());
    const bool numericChanged = m_state.active != state.active || m_state.drawScales != state.drawScales;
    const bool tagsChanged = updateCurveGuideTags(std::move(tags));
    if (numericChanged) {
        m_state = state;
        ++m_generation;
    }
    return recordChanges(numericChanged, tagsChanged);
}

void NumericCurveSource::publishCurveGuideTags(CurveGuideTagPublication tags) {
    publishState(m_state, std::move(tags));
}

bool NumericCurveSource::updateCurveGuideTags(std::optional<CurveGuideTagPublication> tags) {
    if (!tags || m_curveGuideTags == *tags) {
        return false;
    }
    m_curveGuideTags = std::move(*tags);
    return true;
}

NumericCurveSource::Changes NumericCurveSource::recordChanges(bool numeric, bool tags) {
    m_pendingNumeric |= numeric;
    m_pendingTags |= tags;
    if (numeric || tags) {
        ++m_publicationRevision;
    }
    return { m_publicationRevision, numeric, tags };
}

void NumericCurveSource::notify(const Changes& changes) {
    Q_ASSERT(QThread::currentThread() == thread());
    const auto receipt = changes;
    if (receipt.revision != m_publicationRevision) {
        return;
    }
    const QPointer<NumericCurveSource> alive(this);
    if (std::exchange(m_pendingNumeric, false)) {
        Q_EMIT changed();
    }
    if (alive && receipt.revision == m_publicationRevision && std::exchange(m_pendingTags, false)) {
        Q_EMIT curveGuideTagsChanged();
    }
}

}
