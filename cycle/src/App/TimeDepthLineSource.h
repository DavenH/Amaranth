#pragma once

#include <memory>

#include "MeshDepthLineSource.h"
#include "TimeGraphicSource.h"

class SingletonRepo;

// Local render preparation over the existing settled authored Time role. Borrowed
// topology, guide tables and Scratch buffers never escape the owning publication.
class TimeDepthLineSource final {
public:
    struct Publication {
        std::shared_ptr<const DepthLinePresentation::Prepared> lines;
        TimeGraphicSource::Status status { TimeGraphicSource::Status::Empty };
    };

    using Counts = MeshDepthLineSource::Counts;

    explicit TimeDepthLineSource(SingletonRepo& repo);
    ~TimeDepthLineSource();

    TimeDepthLineSource(const TimeDepthLineSource&) = delete;
    TimeDepthLineSource& operator=(const TimeDepthLineSource&) = delete;

    // Admission comes from the settled raw producer, without a second source or
    // Guide validation/preparation pass. Preview render products remain owning.
    Publication prepare(TimeGraphicSource::Status status);
    // Completed owning source facts; no live raw publication is consulted.
    Publication prepare(const TimeGraphicSource::Publication& prepared);
    void retire();
    Counts counts() const;

    // Dependencies are captured during required local preparation. These queries
    // do not scan topology, read tables, or prepare graphical resources.
    bool hasScratchDependency() const;
    bool envelopeAffectsDepth(int group) const;
    bool guideAffectsDepth(int channel) const;

private:
    class Impl;
    std::unique_ptr<Impl> impl;
};
