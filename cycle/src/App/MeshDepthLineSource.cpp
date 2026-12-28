#include <unordered_set>

#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Curve/GuideCurveProvider.h>

#include "MeshDepthLineSource.h"
#include "../Audio/SynthAudioSource.h"
#include "../UI/VisualDsp.h"

class MeshDepthLineSource::Impl final {
public:
    class Access final {
    public:
        Access(Impl& owner, const LinePathPreparation::Context& context, Scratch scratch) :
                owner             (owner)
            ,   visual            (owner.repo.get<VisualDsp>("VisualDsp"))
            ,   audioAccess       (owner.audio.getLock())
            ,   calculationAccess (visual.getCalculationLock())
            ,   provider          (owner.repo.getGuideCurveProviderPtr())
            ,   guideAccess       (provider) {
            owner.scratchChannel = scratch.channel;
            owner.scratchDependency = context.speedApplicable && scratch.channel && *scratch.channel >= 0
                    && scratch.applicable;
            haveSpeed = owner.scratchDependency && owner.library.isScratchChannelActive(*scratch.channel);
        }

        LinePathPreparation::GuideTables guide() {
            return [this](int channel) {
                ++owner.guideReads;
                if (channel >= 0) {
                    owner.guideChannels.insert(channel);
                }
                return provider != nullptr ? provider->getTable(channel) : Buffer<float>();
            };
        }

        Buffer<float> readScratch() {
            envelopeAccess.emplace(visual.getEnvelopeLock());
            ++owner.scratchReads;
            return visual.getScratchContext(*owner.scratchChannel).panelBuffer;
        }

        bool withScratch(const SurfaceOverlayPresentation::ScratchWork& work) {
            std::optional<juce::ScopedLock> access;
            access.emplace(visual.getEnvelopeLock());
            const auto panel = visual.getScratchContext(*owner.scratchChannel).panelBuffer;
            ++owner.scratchReads;
            if (panel.empty()) {
                access.reset();
            }
            return work(panel);
        }

        bool haveSpeed {};

    private:
        Impl& owner;
        VisualDsp& visual;
        juce::ScopedLock audioAccess;
        juce::ScopedLock calculationAccess;
        GuideCurveProvider* provider;
        GuideCurveProvider::ScopedAccess guideAccess;
        std::optional<juce::ScopedLock> envelopeAccess;
    };

    explicit Impl(SingletonRepo& repo) :
            repo    (repo)
        ,   library (repo.get<MeshLibrary>("MeshLibrary"))
        ,   audio   (repo.get<SynthAudioSource>("SynthAudioSource")) {
    }

    void retire() {
        guideChannels.clear();
        scratchChannel.reset();
        scratchDependency = false;
    }

    Publication prepare(const Rasterization::SnapshotView& snapshot, const LinePathPreparation::Context& context,
                        Scratch scratch, const DepthLinePresentation::Visibility& visibility,
                        const std::function<bool(VertCube*)>& cubeAdmitted) {
        retire();
        Access access(*this, context, scratch);
        Buffer<float> scratchPanel;
        if (access.haveSpeed) {
            scratchPanel = access.readScratch();
        }
        return std::make_shared<const DepthLinePresentation::Prepared>(builder.prepare(
                snapshot.colorPoints(), context, { access.guide(), scratchPanel }, access.haveSpeed,
                visibility, cubeAdmitted));
    }

    SurfacePublication prepareSurface(const std::vector<SimpleIcpt>& pairs,
            const SurfaceOverlayPresentation::Context& context, Scratch scratch,
            const std::function<bool(VertCube*)>& cubeAdmitted) {
        retire();
        Access access(*this, context.path, scratch);
        const SurfaceOverlayPresentation::Resources resources {
            access.guide(), [&access](const auto& work) { return access.withScratch(work); }
        };
        return std::make_shared<const SurfaceOverlayPresentation::Prepared>(surfaceBuilder.prepare(
                pairs, context, resources, access.haveSpeed, cubeAdmitted));
    }

    Counts counts() const {
        const auto& work = builder.counts();
        const auto& surface = surfaceBuilder.counts();
        return { work.preparations + surface.preparations, work.lineVisits + surface.lineVisits,
                 work.deformedLines + surface.deformedLines, work.producedPathPoints + surface.producedPathPoints,
                 work.copiedPathPoints + surface.copiedPathPoints, guideReads, scratchReads,
                 surface.copiedInterceptPoints, surface.tagPreparations, surface.tagDimensionVisits };
    }

    bool envelopeAffectsDepth(int group) const {
        return scratchDependency && group >= 0 && group == library.getGroupBindings().scratch
                && library.getCurrentIndex(group) == *scratchChannel;
    }

    bool guideAffectsDepth(int channel) const {
        return channel < 0 ? !guideChannels.empty() : guideChannels.find(channel) != guideChannels.end();
    }

    SingletonRepo& repo;
    MeshLibrary& library;
    SynthAudioSource& audio;
    DepthLinePresentation::Builder builder;
    SurfaceOverlayPresentation::Builder surfaceBuilder;
    std::unordered_set<int> guideChannels;
    std::optional<int> scratchChannel;
    bool scratchDependency {};
    std::size_t guideReads {};
    std::size_t scratchReads {};
};

MeshDepthLineSource::MeshDepthLineSource(SingletonRepo& repo) :
        impl (std::make_unique<Impl>(repo)) {
}

MeshDepthLineSource::~MeshDepthLineSource() = default;

MeshDepthLineSource::Publication MeshDepthLineSource::prepare(
        const Rasterization::SnapshotView& snapshot, const LinePathPreparation::Context& context, Scratch scratch,
        const DepthLinePresentation::Visibility& visibility, const std::function<bool(VertCube*)>& cubeAdmitted) {
    return impl->prepare(snapshot, context, scratch, visibility, cubeAdmitted);
}

MeshDepthLineSource::SurfacePublication MeshDepthLineSource::prepareSurface(
        const std::vector<SimpleIcpt>& pairs, const SurfaceOverlayPresentation::Context& context, Scratch scratch,
        const std::function<bool(VertCube*)>& cubeAdmitted) {
    return impl->prepareSurface(pairs, context, scratch, cubeAdmitted);
}

void MeshDepthLineSource::retire() { impl->retire(); }
MeshDepthLineSource::Counts MeshDepthLineSource::counts() const { return impl->counts(); }
bool MeshDepthLineSource::hasScratchDependency() const { return impl->scratchDependency; }
bool MeshDepthLineSource::envelopeAffectsDepth(int group) const { return impl->envelopeAffectsDepth(group); }
bool MeshDepthLineSource::guideAffectsDepth(int channel) const { return impl->guideAffectsDepth(channel); }
