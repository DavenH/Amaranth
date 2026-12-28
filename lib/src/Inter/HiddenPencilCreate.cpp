#include <utility>

#include "HiddenPencilCreate.h"
#include "../Curve/Mesh/Intercept.h"
#include "../Curve/Mesh/Mesh.h"

HiddenPencilCreate::HiddenPencilCreate(const Mesh& mesh, std::optional<MeshCubeRemoval> removal) :
        target  (&mesh)
    ,   removal (std::move(removal)) {
}

std::optional<HiddenPencilCreate> HiddenPencilCreate::prepare(
        const Mesh& mesh, const Context& context, MeshCubeRemoval::Counts* work) {
    if (context.fitted.size() < 2) {
        return std::nullopt;
    }
    VertCube::ReductionData reduction;
    auto plan = MeshCubeRemovalPlan::range(mesh, { context.fitted.front().x, context.fitted.back().x },
            context.interactionMorph, context.dimensions.x, reduction, work);
    std::optional<MeshCubeRemoval> removal;
    if (plan) {
        removal = MeshCubeRemoval::prepare(mesh, std::move(*plan), work);
        if (!removal) {
            return std::nullopt;
        }
    }
    return HiddenPencilCreate(mesh, std::move(removal));
}

std::optional<MeshCubeReplacement> HiddenPencilCreate::apply(Mesh& mesh, const Context& context,
        const MeshPointCreation::Adjust& adjust, const MeshBeforeDetaching& detaching,
        std::size_t* normalizationVisits) {
    if (target != &mesh || context.fitted.size() < 2) {
        return std::nullopt;
    }
    target = nullptr;
    auto replacement = MeshCubeReplacement::begin(mesh, std::move(removal), detaching);
    if (!replacement) {
        return std::nullopt;
    }
    for (const auto& point : context.fitted) {
        auto insertion = MeshPointCreation::apply(mesh, { mesh, context.intercepts, context.intercepts.size(),
                context.interactionMorph, context.box, point.x, point.y, point.shp,
                context.dimensions.y, context.wraps, false }, context.interactionMorph,
                context.dimensions.x, MeshPointCreation::Order::Append, adjust, normalizationVisits);
        if (insertion && replacement->appendApplied(mesh, std::move(*insertion))) {
            continue;
        }
        if (insertion) {
            const bool restored = insertion->undo(mesh, detaching);
            jassert(restored);
        }
        const bool restored = replacement->undo(mesh, detaching);
        jassert(restored);
        return std::nullopt;
    }
    return replacement;
}
