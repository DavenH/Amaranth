#pragma once

#include <memory>
#include <optional>
#include <vector>

#include <QObject>

#include <UI/Presentation/CurvePresentation.h>
#include <UI/Presentation/CurveViewportPresentation.h>

#include "domain/WaveformSnapshot.h"

namespace CurveGuideTagPresentation {
    struct Prepared;
}

namespace CycleQt {

struct CurveState {
    bool active { true };
    bool drawScales { true };
};

struct CurveStyle {
    bool bipolar {};
    Color above;
    Color below;
    float inactiveAlpha { 0.55f };

    bool operator==(const CurveStyle& other) const;
};

struct CurveLayer {
    std::shared_ptr<const WaveformSnapshot> samples;
    // Prepared fill opacity, including the source's alpha. Activity is applied only once at presentation.
    std::shared_ptr<const std::vector<float>> fillAlpha;
    std::optional<CurvePresentation::Section> section;
    CurveStyle style;
    // World-space single-strip colours; initial colour alpha also drives procedural fill opacity.
    std::optional<CurvePresentation::ColouredSegments> segments;

    bool operator==(const CurveLayer& other) const;
};

struct AxisTextStyle {
    float height {};
    float bottomOffset {};
    float brightness {};
    std::optional<float> topOffset;

    bool operator==(const AxisTextStyle& other) const;
};

struct NumericAxis {
    using Formatter = juce::String (*)(float worldX, int extent);

    int extent {};
    Formatter format {};
    std::optional<juce::Range<float>> visibleDomain;
    AxisTextStyle text;
    // Multiply the world tick before formatting (for example, a duration in seconds).
    float multiplier { 1.f };

    bool operator==(const NumericAxis& other) const;
};

struct VerticalView {
    float y {};
    float height { 1.f };
};

struct CurveMetadata {
    std::optional<NumericAxis> xAxis;
    std::optional<ViewportGeometry::HorizontalGrid> horizontalGrid;
    // A new owning value requests a vertical view. Retain its identity through normal
    // publications so panning/zooming is not reset; horizontal navigation is never changed.
    std::shared_ptr<const VerticalView> verticalView;

    bool operator==(const CurveMetadata& other) const;
};

struct CurveGuideTagPublication {
    std::shared_ptr<const CurveGuideTagPresentation::Prepared> prepared;
    int rawPointSize { 1 };

    bool operator==(const CurveGuideTagPublication& other) const;
};

// A control-thread publication endpoint, not an engine owner or a renderer.
class NumericCurveSource final : public QObject {
    Q_OBJECT
    Q_PROPERTY(quint64 generation READ generation NOTIFY changed)
    Q_PROPERTY(quint64 metadataRevision READ metadataRevision NOTIFY changed)

public:
    struct Changes {
        quint64 revision {};
        bool numeric {};
        bool tags {};
    };

    explicit NumericCurveSource(CurveViewportPresentation presentation, QObject* parent = nullptr);

    std::shared_ptr<const WaveformSnapshot> curve() const { return m_layers.front().samples; }
    const std::vector<CurveLayer>& layers() const { return m_layers; }
    const CurveMetadata& metadata() const { return m_metadata; }
    const CurveViewportPresentation& presentation() const { return m_presentation; }
    CurveStyle primaryStyle() const;
    CurveState state() const { return m_state; }
    quint64 generation() const { return m_generation; }
    quint64 metadataRevision() const { return m_metadataRevision; }
    CurveGuideTagPublication curveGuideTags() const { return m_curveGuideTags; }

    // Install an owning publication without calling observers. A later changed
    // publication retires this receipt, including during notification callbacks.
    Changes install(std::shared_ptr<const WaveformSnapshot> curve, CurveState state,
                    std::optional<CurveGuideTagPublication> tags = std::nullopt);
    Changes installLayers(std::vector<CurveLayer> layers, CurveState state, CurveMetadata metadata = {},
                          std::optional<CurveGuideTagPublication> tags = std::nullopt);
    Changes installState(CurveState state, std::optional<CurveGuideTagPublication> tags = std::nullopt);
    // A current receipt delivers all unsignalled changes in the installed state.
    void notify(const Changes& changes);

    // The primary wrapper retains the original override of the recipe's colour alpha.
    void publish(std::shared_ptr<const WaveformSnapshot> curve, CurveState state,
                 std::optional<CurveGuideTagPublication> tags = std::nullopt);
    void publishLayers(std::vector<CurveLayer> layers, CurveState state, CurveMetadata metadata = {},
                       std::optional<CurveGuideTagPublication> tags = std::nullopt);
    void publishState(CurveState state, std::optional<CurveGuideTagPublication> tags = std::nullopt);
    void publishCurveGuideTags(CurveGuideTagPublication tags);

Q_SIGNALS:
    void changed();
    void curveGuideTagsChanged();

private:
    bool updateCurveGuideTags(std::optional<CurveGuideTagPublication> tags);
    Changes recordChanges(bool numeric, bool tags);

    quint64 m_publicationRevision {};
    quint64 m_generation {};
    quint64 m_metadataRevision {};
    bool m_pendingNumeric {};
    bool m_pendingTags {};
    CurveState m_state;
    CurveMetadata m_metadata;
    CurveGuideTagPublication m_curveGuideTags;
    const CurveViewportPresentation m_presentation;
    std::vector<CurveLayer> m_layers;
};

}
