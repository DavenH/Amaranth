#include <utility>

#include <App/WaveshaperGraphicSource.h>

#include "WaveshaperEditSource.h"

namespace CycleQt {

FlatPointSource waveshaperEditSource(SingletonRepo& repo,
        std::function<void(const FlatPointSource::Change&)> changed) {
    const WaveshaperGraphicSource graphics(repo);
    FlatPointSource result;
    result.currentBinding = [graphics](const auto& target, const Mesh* mesh) {
        return graphics.isPreparedBinding(target, mesh);
    };
    result.currentDisplayBinding = [graphics](const auto& target, const Mesh* mesh) {
        return graphics.isPreparedDisplay(target, mesh);
    };
    result.availableRaw = [graphics] { return graphics.preparedCurrent(); };
    result.captureEffects = [graphics, changed](const auto& target, const Mesh* mesh,
                                               FlatPointSource::PreparationPurpose) {
        SurfaceEditEffects::Source source;
        source.active = [graphics] { return graphics.isCurrentActive(); };
        source.raw = [graphics = graphics, target, mesh]() mutable { return graphics.prepareBoundEdit(target, mesh); };
        source.detail = [graphics = graphics](bool reduced) mutable { graphics.setParameterDetail(reduced); };
        source.publish = [changed, target](bool prepared, bool global) {
            if (changed) {
                changed({ target, prepared, global });
            }
        };
        return source;
    };
    result.captureScalarPreparation = [](const SurfaceEditEffects::Source& source) {
        return [source](bool persistent) {
            if (!source.current || !source.current()) {
                return VertexScalarContext::Preparation {};
            }
            const bool prepared = source.raw() && source.local();
            return VertexScalarContext::Preparation { prepared, persistent, GraphicRefreshRoute::Target };
        };
    };
    result.publishUnprepared = [changed = std::move(changed)](const auto& target) {
        if (changed) {
            changed({ target, false, true });
        }
    };
    return result;
}

}
