#include "RailBends.h"

#include "MorphDimensions.h"

namespace {

using Amaranth::ControlBend;

juce::var encode(const ControlBend& bend) {
    return juce::var(juce::Array<juce::var> { bend.elbow.x, bend.elbow.y, bend.sharpness, bend.weight });
}

bool decode(const juce::var& value, ControlBend& bend) {
    const auto* fields = value.getArray();
    if (fields == nullptr || fields->size() != 4) {
        return false;
    }
    for (const auto& item : *fields) {
        if (!item.isDouble() && !item.isInt() && !item.isInt64()) {
            return false;
        }
    }
    bend.elbow = { (double) (*fields)[0], (double) (*fields)[1] };
    bend.sharpness = (*fields)[2];
    bend.weight = (*fields)[3];
    const auto unit = [](double x) { return x >= 0. && x <= 1.; };
    return unit(bend.elbow.x) && unit(bend.elbow.y) && unit(bend.sharpness)
            && bend.weight >= 1. && bend.weight <= ControlBend::maximumWeight;
}

}

bool RailBend::operator==(const RailBend& other) const {
    return phase == other.phase && amplitude == other.amplitude
            && phaseLift == other.phaseLift && amplitudeLift == other.amplitudeLift;
}

void RailBend::interpolate(int axis, float position, const Vertex& a, const Vertex& b, Vertex& result) const {
    const float span = b.values[axis] - a.values[axis];
    if (span == 0.f || straight()) {
        return;
    }
    const float t = juce::jlimit(0.f, 1.f, (position - a.values[axis]) / span);
    const float u = (float) phase.value(t);
    const float v = phase == amplitude ? u : (float) amplitude.value(t);
    result.values[Vertex::Phase] = juce::jmap(u, a.values[Vertex::Phase], b.values[Vertex::Phase])
            + phaseDepth() * (u - t);
    result.values[Vertex::Amp] = juce::jmap(v, a.values[Vertex::Amp], b.values[Vertex::Amp])
            + amplitudeDepth() * (v - t);
    if (amplitudeLift) {
        result.values[Vertex::Amp] = juce::jlimit(0.f, 1.f, result.values[Vertex::Amp]);
    }
}

size_t RailBends::index(int axis) {
    jassert(axis == Vertex::Time || axis == Vertex::Red || axis == Vertex::Blue);
    return axis == Vertex::Time ? 0 : axis == Vertex::Red ? 1 : 2;
}

const RailBend& RailBends::at(int axis) const {
    return bends[index(axis)];
}

void RailBends::set(int axis, const RailBend& bend) {
    bends[index(axis)] = bend;
}

bool RailBends::empty() const {
    return std::all_of(bends.begin(), bends.end(), [](const auto& bend) { return bend.straight(); });
}

juce::var RailBends::writeJSON() const {
    juce::Array<juce::var> entries;
    for (const int axis : MorphDimensions::axes) {
        const auto& bend = at(axis);
        if (!bend.straight()) {
            juce::Array<juce::var> entry { axis, encode(bend.phase), encode(bend.amplitude) };
            if (bend.phaseLift || bend.amplitudeLift) {
                entry.add(bend.phaseLift);
                entry.add(bend.amplitudeLift);
            }
            entries.add(juce::var(entry));
        }
    }
    return juce::var(entries);
}

bool RailBends::readJSON(const juce::var& data) {
    const auto* entries = data.getArray();
    if (entries == nullptr || entries->size() > 3) {
        return false;
    }
    RailBends result;
    for (const auto& entry : *entries) {
        const auto* fields = entry.getArray();
        if (fields == nullptr || (fields->size() != 3 && fields->size() != 5) || !(*fields)[0].isInt()) {
            return false;
        }
        const int axis = (*fields)[0];
        RailBend bend;
        if (!MorphDimensions::cornerBit(axis) || !result.at(axis).straight()
                || !decode((*fields)[1], bend.phase) || !decode((*fields)[2], bend.amplitude)
                || bend.straight()) {
            return false;
        }
        if (fields->size() == 5) {
            if (!(*fields)[3].isBool() || !(*fields)[4].isBool()) {
                return false;
            }
            bend.phaseLift = (*fields)[3];
            bend.amplitudeLift = (*fields)[4];
        }
        result.set(axis, bend);
    }
    *this = result;
    return true;
}
