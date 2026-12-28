#include "LinePathPreparation.h"

#include "../../Curve/GuideCurveProvider.h"
#include "../../Curve/Rasterization/Policies/Mesh/GuideCurvePolicy.h"

namespace LinePathPreparation {
namespace {

Buffer<float> guideTable(const GuideTables& guide, int channel) {
    return guide ? guide(channel) : Buffer<float>();
}

bool hasHiddenMorphGuide(const Context& context, const Line& line, const GuideTables& guide) {
    if (!context.guideApplicable || context.xDimension == Vertex::Phase || context.yDimension != Vertex::Phase) {
        return false;
    }
    for (int dimension : { Vertex::Red, Vertex::Blue }) {
        if (dimension != line.dimension
                && Rasterization::GuideCurvePolicy::hasMorphAxisGuide(*line.cube, dimension)
                && !guideTable(guide, line.cube->guideCurveAt(dimension)).empty()) {
            return true;
        }
    }
    return false;
}

void addHiddenMorphGuideOffsets(BufferXY output, const Context& context, const Line& line, const GuideTables& guide) {
    if (!hasHiddenMorphGuide(context, line, guide)) {
        return;
    }
    auto morph = context.morph;
    const float step = (line.last.x - line.first.x) / float(resolution - 1);
    for (int dimension : { Vertex::Red, Vertex::Blue }) {
        if (dimension == line.dimension || !Rasterization::GuideCurvePolicy::hasMorphAxisGuide(*line.cube, dimension)) {
            continue;
        }
        const auto table = guideTable(guide, line.cube->guideCurveAt(dimension));
        if (table.empty()) {
            continue;
        }
        const auto sampleGuide = [table](int, float progress) {
            const int tableIndex = juce::jlimit(0, table.size() - 1, int(progress * float(table.size() - 1)));
            return table[tableIndex];
        };
        for (int index = 0; index < resolution; ++index) {
            morph[line.dimension].setValueDirect(line.first.x + step * float(index));
            output.y[index] += Rasterization::GuideCurvePolicy::morphAxisOffset(*line.cube, morph, dimension, sampleGuide);
        }
    }
}

}

int phaseGuideDimension(int pointDimension) {
    switch (pointDimension) {
        case Vertex::Time: return Vertex::Phase;
        case Vertex::Phase: return Vertex::Phase;
        case Vertex::Red: return Vertex::Red;
        default: return Vertex::Blue;
    }
}

int phaseGuideChannel(const VertCube& cube, int pointDimension) {
    switch (pointDimension) {
        case Vertex::Time: return cube.guideCurveAt(Vertex::Phase);
        case Vertex::Phase: return cube.guideCurveAt(Vertex::Phase);
        case Vertex::Red: return cube.guideCurveAt(Vertex::Red);
        default: return cube.guideCurveAt(Vertex::Blue);
    }
}

std::optional<Plan> select(const Context& context, const Line& line, const GuideTables& guide) {
    if (line.cube == nullptr || !(context.guideApplicable || context.speedApplicable)) {
        return std::nullopt;
    }
    Plan plan;
    plan.context = context;
    plan.line = line;
    plan.phaseDimension = phaseGuideDimension(line.dimension);
    plan.phaseChannel = phaseGuideChannel(*line.cube, line.dimension);
    plan.amplitudeChannel = line.cube->guideCurveAt(Vertex::Amp);
    const bool isTime = line.dimension == Vertex::Time;
    const int phaseSource = isTime ? Vertex::Time : plan.phaseDimension;
    plan.adjustSpeed = line.haveSpeed && context.speedApplicable && isTime;
    plan.adjustPhase = phaseSource == line.dimension && plan.phaseChannel >= 0;
    plan.adjustAmplitude = plan.amplitudeChannel >= 0 && (isTime || line.dimension == Vertex::Amp);
    const bool anyGuideAdjustments = (plan.adjustPhase || plan.adjustAmplitude) && context.guideApplicable;
    if (!anyGuideAdjustments && !hasHiddenMorphGuide(context, line, guide)
            && (!plan.adjustSpeed || context.xDimension == Vertex::Phase)) {
        return std::nullopt;
    }
    return plan;
}

bool prepareInto(BufferXY output, Buffer<float> ramp, const Plan& plan, const Resources& resources) {
    jassert(output.size() == resolution && ramp.size() == resolution);
    if (output.size() != resolution || ramp.size() != resolution) {
        return false;
    }
    const auto& first = plan.line.first;
    const auto& second = plan.line.last;
    float redOffset = 0;
    float blueOffset = 0;
    const float invSize = 1 / float(resolution - 0.5);
    const float phaseGain = plan.line.cube->guideCurveAbsGain(plan.phaseDimension);
    const float amplitudeGain = plan.line.cube->guideCurveAbsGain(Vertex::Amp);
    const bool xHasPhase = plan.adjustPhase && plan.context.xDimension == Vertex::Phase;
    const bool yHasAmplitude = plan.adjustAmplitude && plan.context.yDimension == Vertex::Amp;
    auto speed = resources.scratchPanel;
    const auto phase = guideTable(resources.guide, plan.phaseChannel);
    const auto amplitude = guideTable(resources.guide, plan.amplitudeChannel);
    if ((plan.adjustPhase && phase.empty()) || (plan.adjustAmplitude && amplitude.empty())) {
        return false;
    }
    const bool adjustSpeed = plan.adjustSpeed && !speed.empty();
    const float xSlope = (second.x - first.x) * invSize;
    const float ySlope = (second.y - first.y) * invSize;
    int index;
    if (plan.context.xDimension != Vertex::Phase) {
        output.x.ramp(first.x, xSlope);
        if (adjustSpeed) {
            int speedIndex;
            const float scaleX = second.x - first.x;
            const float offsetIndex = first.x * float(speed.size() - 1);
            const float indexScale = scaleX * float(speed.size() - 1) * invSize;
            if (plan.adjustPhase) {
                for (int sample = 0; sample < resolution; ++sample) {
                    speedIndex = juce::jlimit(0, speed.size() - 1, int(offsetIndex + indexScale * sample));
                    const float value = speed[speedIndex];
                    ramp[sample] = value;
                    index = int((phase.size() - 1) * value);
                    output.y[sample] = phaseGain * phase[index];
                }
                output.y.addProduct(ramp, second.y - first.y).add(first.y + redOffset + blueOffset);
            } else {
                if (scaleX < 0.99f) {
                    for (int sample = 0; sample < resolution; ++sample) {
                        speedIndex = juce::jlimit(0, speed.size() - 1, int(offsetIndex + indexScale * sample));
                        output.y[sample] = speed[speedIndex];
                    }
                } else {
                    speed.copyTo(output.y);
                }
                output.y.mul(second.y - first.y).add(first.y + redOffset + blueOffset);
            }
        } else {
            if (plan.adjustPhase) {
                output.y.downsampleFrom(phase);
                output.y.mul(phaseGain);
            } else {
                output.y.zero();
            }
            output.y.add(ramp.ramp(first.y + redOffset + blueOffset, ySlope));
        }
    } else {
        output.zero();
        bool linearX = true;
        bool linearY = true;
        if (adjustSpeed) {
            if (xHasPhase || yHasAmplitude) {
                for (int sample = 0; sample < speed.size(); ++sample) {
                    const float value = speed[sample];
                    index = int((GuideCurveProvider::tableSize - 1) * value);
                    if (xHasPhase) {
                        output.x[sample] = phaseGain * phase[index] + value * (second.x - first.x);
                    }
                    if (yHasAmplitude) {
                        output.y[sample] = amplitudeGain * amplitude[index] + value * (second.y - first.y);
                    }
                }
            }
            linearX = false;
            linearY = false;
            if (xHasPhase) {
                output.x.add(first.x + redOffset + blueOffset);
            } else {
                VecOps::mul(speed, second.x - first.x, output.x);
                output.x.add(first.x + redOffset + blueOffset);
            }
            if (yHasAmplitude) {
                output.y.add(first.y);
            } else {
                speed.copyTo(output.y);
                output.y.mul(second.y - first.y).add(first.y);
            }
        } else {
            if (xHasPhase) {
                output.x.downsampleFrom(phase);
                output.x.mul(phaseGain);
                if (redOffset + blueOffset != 0.f) {
                    output.x.add(redOffset + blueOffset);
                }
            }
            if (yHasAmplitude) {
                output.y.downsampleFrom(amplitude);
                output.y.mul(amplitudeGain);
            }
        }
        if (linearX) {
            output.x.add(ramp.ramp(first.x, xSlope));
        }
        if (linearY) {
            output.y.add(ramp.ramp(first.y, ySlope));
        }
    }
    addHiddenMorphGuideOffsets(output, plan.context, plan.line, resources.guide);
    return true;
}

}
