#include "Session.h"

namespace Effects {

static void setValue(RangedAudioParameter& param, float normalized) {
    if (param.getValue() != normalized) {
        param.beginChangeGesture();
        param.setValueNotifyingHost(normalized);
        param.endChangeGesture();
    }
}

TailSession::Change TailSession::capture(Edit kind, int side) const {
    Change change { kind, side, tail.linked };
    const ScopedLock guard(tail.lock);
    for (int c = 0; c < 2; ++c) {
        if (kind != Edit::Stereo && c != side) {
            continue;
        }
        const auto& design = tail.channels[c];
        auto& snapshot = change.designs.emplace_back();
        if (kind != Edit::Envelope) {
            snapshot.mesh = design.mesh;
        }
        if (kind != Edit::Mesh) {
            snapshot.curve = design.curve;
            snapshot.onset = design.onset;
            for (int i = 0; i < 5; ++i) {
                change.values.push_back(effect.state.getParameter(TailTiming::parameter(i, c))->getValue());
            }
        }
    }
    return change;
}

void TailSession::begin(Edit kind) {
    before = capture(kind, tail.side());
}

void TailSession::finish() {
    if (!before) {
        return;
    }
    auto change = std::move(*before);
    before.reset();
    const auto now = capture(change.kind, change.side);
    if (change.linked == now.linked && now.values == change.values && now.designs == change.designs) {
        return;
    }
    if (history[0].size() >= 64) {
        history[0].erase(history[0].begin());
    }
    history[0].push_back(std::move(change));
    history[1].clear();
    effect.modelChanged();
}

void TailSession::undo(bool redo) {
    if (!available(redo)) {
        return;
    }
    auto change = std::move(history[redo].back());
    history[redo].pop_back();
    history[!redo].push_back(capture(change.kind, change.kind == Edit::Stereo ? tail.side() : change.side));
    const ScopedLock guard(tail.lock);
    tail.linked = change.linked;
    tail.selected = change.side;
    int offset = 0;
    for (int i = 0; i < (int) change.designs.size(); ++i) {
        const int c = change.kind == Edit::Stereo ? i : change.side;
        auto& design = tail.channels[c];
        auto& snapshot = change.designs[i];
        if (change.kind != Edit::Envelope) {
            design.mesh = std::move(snapshot.mesh);
        }
        if (change.kind != Edit::Mesh) {
            design.curve = std::move(snapshot.curve);
            design.onset = snapshot.onset;
            for (int j = 0; j < 5; ++j) {
                setValue(*effect.state.getParameter(TailTiming::parameter(j, c)), change.values[offset++]);
            }
        }
    }
    tail.changed();
    effect.modelChanged();
}

bool TailSession::available(bool redo) const { return !history[redo].empty(); }

void TailSession::reset() {
    history[0].clear();
    history[1].clear();
    before.reset();
    focus = 3;
    time = 0.25f;
}

void TailSession::copyParameters(int from, int to) {
    for (int i = 0; i < 5; ++i) {
        const auto value = effect.state.getParameter(TailTiming::parameter(i, from))->getValue();
        setValue(*effect.state.getParameter(TailTiming::parameter(i, to)), value);
    }
}

bool TailSession::different() const {
    const auto snapshot = capture(Edit::Stereo, 0);
    return !(snapshot.designs[0] == snapshot.designs[1])
            || !std::equal(snapshot.values.begin(), snapshot.values.begin() + 5, snapshot.values.begin() + 5);
}

void TailSession::select(int channel) {
    const ScopedLock guard(tail.lock);
    if (tail.linked) {
        begin(Edit::Stereo);
        tail.channels[1] = tail.channels[0];
        copyParameters(0, 1);
        tail.linked = false;
        tail.changed();
        finish();
    }
    tail.selected = channel;
    ++tail.revision;
    tail.wake();
}

void TailSession::link(int source) {
    const ScopedLock guard(tail.lock);
    begin(Edit::Stereo);
    if (source == 1) {
        tail.channels[0] = tail.channels[1];
        copyParameters(1, 0);
    }
    tail.linked = true;
    tail.selected = 0;
    tail.changed();
    finish();
}

}
