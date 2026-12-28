#include <utility>

#include <App/IrModellerGraphicSource.h>
#include <App/SingletonRepo.h>
#include <Audio/Effects/IrModeller.h>

#include "IrModellerEditSource.h"

namespace CycleQt {

FlatPointSource irModellerEditSource(SingletonRepo& repo,
        std::function<void(const FlatPointSource::Change&)> changed,
        std::function<void(const MeshLibrary::LayerTarget&, bool)> detail) {
    const IrModellerGraphicSource graphics(repo);
    auto* effect = &repo.get<IrModeller>("IrModeller");
    FlatPointSource result;
    result.currentBinding = [graphics](const auto& target, const Mesh* mesh) {
        return graphics.isCurrentBinding(target, mesh);
    };
    result.currentDisplayBinding = [graphics](const auto& target, const Mesh* mesh) {
        return graphics.isCurrentDisplayBinding(target, mesh);
    };
    result.availableRaw = [graphics] { return graphics.preparedCurrent(); };
    result.captureEffects = [graphics, effect, changed, detail = std::move(detail)](
            const auto& target, const Mesh* mesh, FlatPointSource::PreparationPurpose purpose) {
        SurfaceEditEffects::Source source;
        source.active = [effect] { return effect->willBeEnabled(); };
        source.raw = [graphics = graphics, target, mesh, purpose]() mutable {
            return purpose == FlatPointSource::PreparationPurpose::AuthoredEdit
                    ? graphics.prepareAuthoredEdit(target, mesh) : graphics.prepareBoundEdit(target, mesh);
        };
        source.detail = [detail, target](bool reduced) {
            if (detail) {
                detail(target, reduced);
            }
        };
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
            if (!source.current()) {
                return VertexScalarContext::Preparation {};
            }
            if (source.publish) {
                source.publish(prepared, true);
            }
            if (!source.current()) {
                return VertexScalarContext::Preparation {};
            }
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
