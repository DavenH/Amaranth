#include <cmath>

#include "MeshVertexMovement.h"

#include "../Curve/Mesh/CollisionDetector.h"
#include "../Util/NumberUtils.h"

namespace MeshVertexMovement {
namespace {

bool write(VertexValueBatch& packet, Vertex& vertex, const VertexValueDelta& delta) {
    if (!VertexValueEdit::apply(vertex, delta)) {
        return false;
    }
    packet.writes.push_back({ &vertex, delta });
    return true;
}

bool write(VertexValueBatch& packet, Vertex& vertex, int dimension, float value) {
    return write(packet, vertex, { dimension, vertex.values[dimension], value });
}

void reject(Result& result) {
    const bool restored = result.packet.apply(VertexValueBatch::Direction::Inverse);
    jassert(restored);
    result.packet.writes.clear();
    result.valid = false;
}

bool translate(Context& context, std::vector<VertexFrame>& frames, const Vertex2& diff, Result& result,
               bool& changed) {
    constexpr float proximityThreshold = 0.001f;
    for (const auto& frame : frames) {
        ++result.work.frameVisits;
        auto* vertex = frame.vert;
        auto* cube = vertex->getNumOwners() > 0
                ? MeshSelectionGeometry::closestOwner(*vertex, context.ownerMorph, context.envelope, context.reduction) : nullptr;
        const auto proposed = PointListInteraction::translation(*vertex,
                context.dimensions.x, context.dimensions.y, diff, context.phaseLimits(vertex), context.yLimits);
        if (!proposed) {
            continue;
        }
        auto x = (*proposed)[0];
        if (context.is3D && cube != nullptr) {
            if (const auto* opposite = cube->getOtherVertexAlong(context.dimensions.x, vertex)) {
                const float oppositeX = opposite->values[context.dimensions.x];
                if (fabsf(oppositeX - x.after) < proximityThreshold) {
                    x.after = x.before > oppositeX ? oppositeX + proximityThreshold : oppositeX - proximityThreshold;
                }
            }
        }
        if (!write(result.packet, *vertex, x) || !write(result.packet, *vertex, (*proposed)[1])) {
            return false;
        }
        changed |= x.changed() || (*proposed)[1].changed();
    }
    return true;
}

bool validate(Context& context, Result& result) {
    if (!context.checkCollisions) {
        return true;
    }
    ++result.work.collisionChecks;
    return context.collision.validate();
}

void updateLastValid(std::vector<VertexFrame>& frames, const Dimensions& dimensions, Result& result) {
    for (auto& frame : frames) {
        ++result.work.frameVisits;
        frame.lastValid = Vertex2(frame.vert->values[dimensions.x], frame.vert->values[dimensions.y]);
    }
}

bool normalizeInto(Mesh& mesh, bool wraps, VertexValueBatch& packet, std::size_t* cubeVisits) {
    if (!wraps) {
        return true;
    }
    for (auto* cube : mesh.getCubes()) {
        if (cubeVisits != nullptr) {
            ++*cubeVisits;
        }
        bool allAboveOne = true;
        bool anyNegative = false;
        for (int index = 0; index < int(VertCube::numVerts); ++index) {
            const float phase = cube->getVertex(index)->values[Vertex::Phase];
            allAboveOne &= phase >= 1;
            anyNegative |= phase < 0;
            jassert(phase < 2);
        }
        if (allAboveOne || anyNegative) {
            for (int index = 0; index < int(VertCube::numVerts); ++index) {
                auto& vertex = *cube->getVertex(index);
                if (!write(packet, vertex, Vertex::Phase,
                           vertex.values[Vertex::Phase] + (allAboveOne ? -1 : 1))) {
                    return false;
                }
            }
        }
    }
    return true;
}

}

VertexValueBatch normalizeLinePhases(Mesh& mesh, bool wraps, std::size_t* cubeVisits) {
    VertexValueBatch packet;
    if (!normalizeInto(mesh, wraps, packet, cubeVisits)) {
        const bool restored = packet.apply(VertexValueBatch::Direction::Inverse);
        jassert(restored);
        packet.writes.clear();
    }
    return packet;
}

Result apply(Context& context, const PointListInteraction::Motion& motion) {
    Result result;
    if (!context.phaseLimits) {
        return result;
    }
    result.valid = true;
    Vertex2 candidate(motion.candidate);
    const Vertex2& old = motion.before;
    const Vertex2& newXY = motion.clamped;
    const Vertex2& limitedDiff = motion.limitedDiff;
    Vertex2 bestNew(newXY);
    Vertex2 bestOld(old);
    Vertex2 last;
    bool passed = true;
    bool changed = false;
    if (!translate(context, context.frames.xy, limitedDiff, result, changed)
            || !translate(context, context.frames.horizontal, { limitedDiff.x, 0 }, result, changed)) {
        reject(result);
        return result;
    }
    if (!context.dimensionCheck) {
        result.prepareLocal = candidate != old || (context.dimensions.numHidden() == 0 && changed);
        return result;
    }
    if (context.checkCollisions) {
        ++result.work.collisionSetups;
        context.collision.setCurrentSelection(&context.mesh, context.frames.all);
        passed = validate(context, result);
    }
    if (!passed) {
        Vertex2 currentDiff;
        constexpr int iterations = 8;
        constexpr float threshold = 0.002f;
        bestNew = newXY;
        bestOld = old;
        candidate = old;
        passed = true;
        for (int iteration = 0; iteration < iterations; ++iteration) {
            ++result.work.refinementSteps;
            const Vertex2 target = passed ? bestNew : bestOld;
            auto& valueToUpdate = passed ? bestOld : bestNew;
            valueToUpdate = candidate;
            candidate = (candidate + target) * 0.5f;
            currentDiff = candidate - old;
            for (const auto& frame : context.frames.all) {
                ++result.work.frameVisits;
                float value = frame.lastValid.x + currentDiff.x;
                NumberUtils::constrain(value, context.currentPhaseLimits);
                if (!write(result.packet, *frame.vert, context.dimensions.x, value)) {
                    reject(result);
                    return result;
                }
            }
            if (context.is3D) {
                for (const auto& frame : context.frames.xy) {
                    ++result.work.frameVisits;
                    float value = frame.lastValid.y + currentDiff.y;
                    NumberUtils::constrain(value, context.yLimits);
                    if (!write(result.packet, *frame.vert, context.dimensions.y, value)) {
                        reject(result);
                        return result;
                    }
                }
            }
            passed = validate(context, result);
            const Vertex2 diffToLast = last - candidate;
            if (passed && diffToLast.isSmallerThan(threshold)) {
                break;
            }
            last = candidate;
        }
        if (!passed) {
            candidate = old;
            for (const auto& frame : context.frames.all) {
                ++result.work.frameVisits;
                if (!write(result.packet, *frame.vert, context.dimensions.x, frame.lastValid.x)) {
                    reject(result);
                    return result;
                }
            }
            if (context.is3D) {
                for (const auto& frame : context.frames.xy) {
                    ++result.work.frameVisits;
                    if (!write(result.packet, *frame.vert, context.dimensions.y, frame.lastValid.y)) {
                        reject(result);
                        return result;
                    }
                }
            }
            jassert(!context.checkCollisions || validate(context, result));
        }
        if (!context.is3D) {
            for (const auto& frame : context.frames.xy) {
                ++result.work.frameVisits;
                float value = frame.vert->values[context.dimensions.y] + limitedDiff.y;
                NumberUtils::constrain(value, context.yLimits);
                if (!write(result.packet, *frame.vert, context.dimensions.y, value)) {
                    reject(result);
                    return result;
                }
            }
        }
    }
    if (passed) {
        updateLastValid(context.frames.horizontal, context.dimensions, result);
        updateLastValid(context.frames.xy, context.dimensions, result);
        updateLastValid(context.frames.all, context.dimensions, result);
    }
    if (!normalizeInto(context.mesh, context.wrapsPhase, result.packet, &result.work.phaseCubeVisits)) {
        reject(result);
        return result;
    }
    result.prepareLocal = candidate != old;
    return result;
}

}
