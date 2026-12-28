#include <algorithm>
#include <cmath>

#include <Obj/MorphPosition.h>
#include <Util/NumberUtils.h>

#include "Intercept.h"
#include "Mesh.h"
#include "MeshCubeConstruction.h"
#include "VertCube.h"

namespace MeshCubeConstruction {
    MorphPosition constrainInsertionBox(MorphPosition position, float minimumLength) {
        position.time.setValueDirect(juce::jlimit(0.f, 1.f - minimumLength, position.time.getTargetValue()));
        position.red.setValueDirect(juce::jlimit(0.f, 1.f - minimumLength, position.red.getTargetValue()));
        position.blue.setValueDirect(juce::jlimit(0.f, 1.f - minimumLength, position.blue.getTargetValue()));
        NumberUtils::constrain(position.timeDepth, minimumLength, 1.f - position.time);
        NumberUtils::constrain(position.redDepth, minimumLength, 1.f - position.red);
        NumberUtils::constrain(position.blueDepth, minimumLength, 1.f - position.blue);
        return position;
    }

    void initialisePoint(VertCube& cube, const MorphPosition& box, float phase, float amplitude) {
        cube.initVerts(box);
        for (int index = 0; index < static_cast<int>(VertCube::numVerts); ++index) {
            cube.getVertex(index)->values[Vertex::Phase] = phase;
            cube.getVertex(index)->values[Vertex::Amp] = amplitude;
        }
    }

    void finishPoint(VertCube& cube, float curve) {
        for (int index = 0; index < static_cast<int>(VertCube::numVerts); ++index) {
            cube.getVertex(index)->addOwner(&cube);
            if (curve >= 0) {
                cube.getVertex(index)->values[Vertex::Curve] = curve;
            }
        }
    }

    namespace {

        void oneIntercept(VertCube& added, const VertCube& first, const MorphPosition& interactionMorph,
                          const MorphPosition& box, float phase, float amplitude, VertCube::ReductionData& reduction) {
            first.getFinalIntercept(reduction, interactionMorph);
            if (reduction.pointOverlaps) {
                const float difference = phase - reduction.v.values[Vertex::Phase];
                for (int index = 0; index < int(VertCube::numVerts); ++index) {
                    auto* vertex = added.getVertex(index);
                    *vertex = *first.getVertex(index);
                    vertex->values[Vertex::Phase] += difference;
                    vertex->values[Vertex::Amp] = amplitude;
                }
            } else {
                initialisePoint(added, box, phase, amplitude);
            }
        }

        void multipleIntercepts(VertCube& added, const std::vector<Intercept>& intercepts,
                                const MorphPosition& interactionMorph, float phase, float amplitude,
                                int yDimension, bool wraps, VertCube::ReductionData& reduction) {
            VertCube* rightLine = nullptr;
            VertCube* leftLine = nullptr;
            const Intercept* right = nullptr;
            const Intercept* left = nullptr;
            const auto* first = &intercepts.front();
            const auto* last = &intercepts.back();

            if (intercepts.size() > 1 && phase >= last->x || phase <= first->x) {
                leftLine = first->cube;
                rightLine = last->cube;
                left = first;
                right = last;
            } else {
                for (int index = 0; index < int(intercepts.size()) - 1; ++index) {
                    if (NumberUtils::within(phase, intercepts[index].x, intercepts[index + 1].x)) {
                        left = &intercepts[index];
                        leftLine = left->cube;
                        int offset = 1;
                        while (leftLine == nullptr && index - offset >= 0) {
                            left = &intercepts[index - offset];
                            leftLine = left->cube;
                        }
                        right = &intercepts[index + 1];
                        rightLine = right->cube;
                    }
                }
            }
            jassert(leftLine && rightLine);
            if (leftLine == nullptr || rightLine == nullptr || left == nullptr || right == nullptr) {
                return;
            }

            const float leftPhase = left->x;
            const float rightPhase = right->x;
            // Preserve the original precedence: the left-of-range case extrapolates
            // even when the rasterizer wraps.
            if (!wraps && phase > rightPhase || phase < leftPhase) {
                const auto* copied = phase > rightPhase ? rightLine : leftLine;
                const float difference = phase - (phase > rightPhase ? rightPhase : leftPhase);
                for (int index = 0; index < int(VertCube::numVerts); ++index) {
                    auto* vertex = added.getVertex(index);
                    *vertex = *copied->getVertex(index);
                    vertex->values[Vertex::Phase] += difference;
                }
            } else {
                float leftOffset = 0;
                float rightOffset = 0;
                if (phase > rightPhase) {
                    leftOffset = 1;
                } else if (phase < leftPhase) {
                    rightOffset = -1;
                }
                const float wrappedLeft = leftPhase + leftOffset;
                const float wrappedRight = rightPhase + rightOffset;
                const float difference = phase - wrappedLeft;
                const float span = wrappedLeft - wrappedRight;
                const float portion = span == 0 ? 1 : 1 - fabsf(difference / span);
                for (int index = 0; index < int(VertCube::numVerts); ++index) {
                    auto* vertex = added.getVertex(index);
                    auto* rightVertex = rightLine->getVertex(index);
                    auto* leftVertex = leftLine->getVertex(index);
                    *vertex = *leftVertex * portion + *rightVertex * (1 - portion);
                    vertex->values[Vertex::Phase] =
                            (leftVertex->values[Vertex::Phase] + leftOffset) * portion
                            + (rightVertex->values[Vertex::Phase] + rightOffset) * (1 - portion);
                }
            }
            if (yDimension == Vertex::Amp) {
                for (int index = 0; index < int(VertCube::numVerts); ++index) {
                    auto* vertex = added.getVertex(index);
                    vertex->owners.clear();
                    vertex->values[Vertex::Amp] = amplitude;
                }
            }
            added.getFinalIntercept(reduction, interactionMorph);
            if (reduction.pointOverlaps) {
                const float phaseOffset = phase - reduction.v.values[Vertex::Phase];
                for (int index = 0; index < int(VertCube::numVerts); ++index) {
                    added.getVertex(index)->values[Vertex::Phase] += phaseOffset;
                }
            }
        }

        void spanBox(VertCube& added, const MorphPosition& box, bool is3D, int yDimension,
                     VertCube::ReductionData& reduction) {
            const float times[] { box.time, box.timeEnd() };
            const float reds[] { box.red, box.redEnd() };
            const float blues[] { box.blue, box.blueEnd() };
            int index = 0;
            for (float time : times) {
                for (float red : reds) {
                    for (float blue : blues) {
                        auto* vertex = added.getVertex(index);
                        vertex->values[Vertex::Time] = time;
                        vertex->values[Vertex::Red] = red;
                        vertex->values[Vertex::Blue] = blue;
                        if (is3D) {
                            reduction = {};
                            added.getFinalIntercept(reduction, MorphPosition(time, red, blue));
                        }
                        if (is3D && reduction.pointOverlaps) {
                            vertex->values[yDimension] = reduction.v.values[yDimension];
                        }
                        ++index;
                    }
                }
                if (index >= int(VertCube::numVerts)) {
                    break;
                }
            }
        }

    }

    bool point(VertCube& added, const PointContext& context, VertCube::ReductionData& reduction) {
        if (context.interceptCount == 0) {
            initialisePoint(added, context.box, context.phase, context.amplitude);
        } else if (context.interceptCount == 1) {
            const auto& cubes = context.mesh.getCubes();
            const VertCube* first = cubes.empty() ? nullptr : cubes.front();
            if (first == nullptr && !context.is3D && context.helperIntercepts.size() == 1) {
                first = context.helperIntercepts.front().cube;
            }
            if (first == nullptr) {
                return false;
            }
            oneIntercept(added, *first, context.interactionMorph,
                    context.box, context.phase, context.amplitude, reduction);
        } else {
            multipleIntercepts(added, context.helperIntercepts, context.interactionMorph,
                    context.phase, context.amplitude, context.yDimension, context.wraps, reduction);
        }
        if (context.interceptCount != 0) {
            spanBox(added, context.box, context.is3D, context.yDimension, reduction);
        }
        finishPoint(added, context.curve);
        return true;
    }

    std::size_t insertionIndex(const Mesh& mesh, const VertCube& added, const MorphPosition& ownerMorph, int xDimension) {
        VertCube::ReductionData addedIntercept;
        added.getFinalIntercept(addedIntercept, ownerMorph);
        const auto& cubes = mesh.getCubes();
        auto insertion = cubes.end();
        if (addedIntercept.pointOverlaps) {
            insertion = std::find_if(cubes.begin(), cubes.end(), [&](const VertCube* cube) {
                VertCube::ReductionData intercept;
                cube->getFinalIntercept(intercept, ownerMorph);
                return intercept.pointOverlaps && intercept.v.values[xDimension] > addedIntercept.v.values[xDimension];
            });
        }
        return static_cast<std::size_t>(insertion - cubes.begin());
    }
}
