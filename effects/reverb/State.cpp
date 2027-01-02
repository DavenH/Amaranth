#include "State.h"

namespace Effects {

void TailDesign::save(ValueTree tree) const {
    auto tail = curve.save();
    tail.setProperty("attackX", onset.elbow.x, nullptr);
    tail.setProperty("attackY", onset.elbow.y, nullptr);
    tail.setProperty("attackSharpness", onset.sharpness, nullptr);
    tree.appendChild(tail, nullptr);
    tree.appendChild(mesh.save(), nullptr);
}

TailDesign TailDesign::load(ValueTree tree) {
    TailDesign design;
    const auto tail = tree.getChildWithName("Tail");
    design.curve = TailEnvelope::load(tail, {});
    if (design.curve.mode == TailEnvelope::Mode::Natural) {
        design.curve.mode = TailEnvelope::Mode::Linear;
    }
    design.mesh = TailMesh::load(tree.getChildWithName("TailMesh"));
    const double x = tail.getProperty("attackX", 0.26);
    const double y = tail.getProperty("attackY", 0.72);
    const double s = tail.getProperty("attackSharpness", 0.12);
    if (x >= 0 && x <= 1 && y >= 0 && y <= 1 && s >= 0 && s <= 1) {
        design.onset = { { x, y }, s };
    }
    return design;
}

bool TailDesign::operator==(const TailDesign& other) const {
    return curve.mode == other.curve.mode && curve.points == other.curve.points
            && onset == other.onset && mesh.rails == other.mesh.rails;
}

String TailTiming::parameter(int anchor, int channel) {
    constexpr const char* names[] { "early", "body", "tail", "preDelay", "attack" };
    return String(names[anchor]) + (channel ? "Right" : "");
}

TailTiming TailTiming::read(const Processor& effect, int channel) {
    const auto read = [&](int i) { return effect.state.getRawParameterValue(parameter(i, channel))->load(); };
    return { read(3), read(4), { read(0), read(1), read(2) } };
}

TailEnvelope TailTiming::resolved(const TailDesign& design, float length) const {
    auto envelope = design.curve;
    const double start = jmin(0.98, delay / (1000. * length));
    const double peak = jmin(0.99, start + attack / (1000. * length));
    for (auto& p : envelope.points) {
        if (p.anchor >= 0) {
            p.db = db[p.anchor];
        }
        p.time = jmap(p.time, peak, 1.);
    }
    envelope.points.insert(envelope.points.begin(), TailPoint { start, -48, 3, design.onset });
    return envelope;
}

void TailTiming::store(TailDesign& design, TailEnvelope resolved) {
    design.onset = resolved.points.front().bend;
    resolved.points.erase(resolved.points.begin());
    const double peak = resolved.points.front().time;
    for (auto& p : resolved.points) {
        p.time = (p.time - peak) / (1 - peak);
    }
    design.curve = std::move(resolved);
}

void TailState::wake() const {
    // Thread::notify locks a mutex. Host automation can arrive on the
    // audio thread and is picked up by the worker's timed wait instead.
    if (worker && MessageManager::existsAndIsCurrentThread()) {
        worker->notify();
    }
}

void TailState::requestAudition() {
    audition = true;
    wake();
}

void TailState::changed() {
    ++edits;
    ++revision;
    wake();
}

void TailState::restore(ValueTree tree) {
    const ScopedLock guard(lock);
    const auto right = tree.getChildWithName("Right");
    linked = !right.isValid();
    selected = right.isValid() && (bool) right["selected"] ? 1 : 0;
    channels[0] = TailDesign::load(tree);
    channels[1] = TailDesign::load(right);
    for (const char* tag : { "Right", "Tail", "TailMesh" }) {
        tree.removeChild(tree.getChildWithName(tag), nullptr);
    }
    ++recall;
    changed();
}

void TailState::save(ValueTree tree) const {
    const ScopedLock guard(lock);
    channels[0].save(tree);
    if (!linked) {
        ValueTree right("Right", { { "selected", selected.load() } });
        channels[1].save(right);
        tree.appendChild(right, nullptr);
    }
}

void TailState::publish(Amaranth::SignalPreview images, Image colours) {
    const ScopedLock guard(lock);
    preview = std::move(images);
    map = std::move(colours);
    ++revision;
}

}
