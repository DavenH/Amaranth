#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Inter/MorphPositioner.h>

#include "TimeDepthLineSource.h"
#include "CycleLayerGroups.h"
#include "../UI/Presentation/WaveformPresentation.h"
#include "../Util/CycleEnums.h"

class TimeDepthLineSource::Impl final {
public:
    explicit Impl(SingletonRepo& repo) :
            repo     (repo)
        ,   library  (repo.get<MeshLibrary>("MeshLibrary"))
        ,   settings (repo.get<Settings>("Settings"))
        ,   raw      (repo)
        ,   depth    (repo) {
    }

    Publication prepare(TimeGraphicSource::Status status, const TimeGraphicSource::Publication* captured) {
        depth.retire();
        Publication result { nullptr, status };
        if (status != TimeGraphicSource::Status::Ready && status != TimeGraphicSource::Status::Empty) {
            return result;
        }
        const auto prepared = captured != nullptr ? *captured : raw.preparedCurrent();
        if (library.getEffectiveMesh(LayerGroups::GroupTime) == nullptr) {
            result.status = TimeGraphicSource::Status::MissingMesh;
            return result;
        }
        const auto style = WaveformPresentation::style();
        const auto* properties = library.getCurrentProps(LayerGroups::GroupTime);
        const LinePathPreparation::Context context {
            Vertex::Phase, Vertex::Amp, style.guidePathsApplicable, style.speedPathsApplicable,
            repo.getMorphPosition().getMorphPosition()
        };
        const MeshDepthLineSource::Scratch scratch {
            properties != nullptr ? std::optional<int>(properties->scratchChan) : std::nullopt,
            WaveformPresentation::scratchApplicable(settings.getGlobalSetting(AppSettings::ViewStage))
        };
        result.lines = depth.prepare(prepared.snapshot, context, scratch);
        return result;
    }

    SingletonRepo& repo;
    MeshLibrary& library;
    Settings& settings;
    TimeGraphicSource raw;
    MeshDepthLineSource depth;
};

TimeDepthLineSource::TimeDepthLineSource(SingletonRepo& repo) :
        impl (std::make_unique<Impl>(repo)) {
}

TimeDepthLineSource::~TimeDepthLineSource() = default;

TimeDepthLineSource::Publication TimeDepthLineSource::prepare(TimeGraphicSource::Status status) {
    return impl->prepare(status, nullptr);
}

TimeDepthLineSource::Publication TimeDepthLineSource::prepare(const TimeGraphicSource::Publication& prepared) {
    return impl->prepare(prepared.status, &prepared);
}

void TimeDepthLineSource::retire() { impl->depth.retire(); }
TimeDepthLineSource::Counts TimeDepthLineSource::counts() const { return impl->depth.counts(); }
bool TimeDepthLineSource::hasScratchDependency() const { return impl->depth.hasScratchDependency(); }
bool TimeDepthLineSource::envelopeAffectsDepth(int group) const { return impl->depth.envelopeAffectsDepth(group); }
bool TimeDepthLineSource::guideAffectsDepth(int channel) const { return impl->depth.guideAffectsDepth(channel); }
