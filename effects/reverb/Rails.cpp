#include <set>

#include "SpectralMesh.h"

namespace Effects {

using namespace juce;

TailMesh::TailMesh() {
    for (int i = 0; i <= octaves; ++i) {
        const float phase = (float) i / octaves;
        rails.push_back({ { 0, phase }, { 1, phase } });
    }
}

TailMesh TailMesh::sweep(float start, float end, float width, float gain) {
    TailMesh result;
    result.rails.clear();
    const auto phase = [](float hz) { return std::log2(hz / firstHz) / octaves; };
    const auto add = [&](float from, float to, float db, float sharpness = 0.45f) {
        const Amaranth::ControlBend bend({ 0.32, 0.71 }, 0.12);
        result.rails.push_back({ { 0, phase(from), db, sharpness, bend }, { 1, phase(to), db, sharpness } });
    };
    add(firstHz, firstHz, 0);
    add(92, 92, 1.6f);
    add(240, 240, -1);
    add(start, end, 4.2f, 0.58f);
    add(width * start, width * end, gain);
    add(16000, 16000, gain);
    result.pair = 3;
    return result;
}

int TailMesh::key(int band, float time) const {
    const auto& rail = rails[band];
    for (int i = 0; i < (int) rail.size(); ++i) {
        if (std::abs(rail[i].time - time) < 0.00001f) {
            return i;
        }
    }
    return -1;
}

TailMesh::Pole TailMesh::at(int band, float time) const {
    const auto& r = rails[band];
    auto b = std::lower_bound(r.begin(), r.end(), time,
            [](const Pole& point, float t) { return point.time < t; });
    if (b == r.end()) {
        return r.back();
    }
    if (b == r.begin() || b->time == time) {
        return *b;
    }
    const auto& a = *(b - 1);
    const float amount = (float) a.bend.value((time - a.time) / (b->time - a.time));
    return { time, jmap(amount, a.phase, b->phase), jmap(amount, a.db, b->db),
            jmap(amount, a.sharpness, b->sharpness) };
}

int TailMesh::split(int band, float time) {
    const int found = key(band, time);
    if (found >= 0) {
        return found;
    }
    auto& rail = rails[band];
    auto pole = at(band, time);
    auto b = std::find_if(rail.begin(), rail.end(), [time](const Pole& p) { return p.time > time; });
    auto& a = *(b - 1);
    const float u = (time - a.time) / (b->time - a.time);
    pole.bend = a.bend.retained(u, 1);
    a.bend = a.bend.retained(0, u);
    const int index = (int) (b - rail.begin());
    rail.insert(b, pole);
    return index;
}

int TailMesh::pin(int band, float time) {
    const int mate = paired(band) ? pair + (band == pair) : band;
    for (int i : { band, mate }) {
        if (rails[i].size() >= maxKeys && key(i, time) < 0) {
            return -1;
        }
    }
    time = jlimit(0.f, 1.f, time);
    if (mate != band) {
        split(mate, time);
    }
    return split(band, time);
}

bool TailMesh::ordered(int low, int high) const {
    // A bend between two otherwise valid keys can cross the next rail.
    // Within a span each frequency is monotone. Disjoint ranges need no further tests.
    for (int band = jmax(1, low); band <= jmin(size() - 1, high + 1); ++band) {
        const auto separated = [&](auto& self, float a, float b, int depth) -> bool {
            const float x = at(band - 1, a).phase, y = at(band, a).phase;
            const float u = at(band - 1, b).phase, v = at(band, b).phase;
            if (x >= y || u >= v) {
                return false;
            }
            if (depth == 0 || jmax(x, u) < jmin(y, v)) {
                return true;
            }
            const float mid = (a + b) / 2;
            return self(self, a, mid, depth - 1) && self(self, mid, b, depth - 1);
        };
        const auto& a = rails[band - 1];
        const auto& b = rails[band];
        size_t i = 1, j = 1;
        float t = 0;
        while (i < a.size() && j < b.size()) {
            const float next = jmin(a[i].time, b[j].time);
            if (!separated(separated, t, next, 9)) {
                return false;
            }
            i += a[i].time == next;
            j += b[j].time == next;
            t = next;
        }
    }
    return true;
}

void TailMesh::unpin(int band, float time) {
    const int first = paired(band) ? pair : band;
    const int end = paired(band) ? pair + 1 : band;
    std::optional<Pole> removed[2];
    for (int i = first; i <= end; ++i) {
        const int k = key(i, time);
        auto& rail = rails[i];
        if (k > 0 && k + 1 < (int) rail.size()) {
            removed[i - first] = rail[k];
            rail.erase(rail.begin() + k);
        }
    }
    if (!ordered(first, end)) {
        for (int i = first; i <= end; ++i) {
            if (removed[i - first]) {
                auto& r = rails[i];
                auto after = std::find_if(r.begin(), r.end(), [time](auto& p) { return p.time > time; });
                r.insert(after, *removed[i - first]);
            }
        }
    }
}

float TailMesh::move(int band, int index, float time, float phase) {
    auto& p = rails[band][index];
    const int first = paired(band) ? pair : band;
    const int last = paired(band) ? pair + 1 : band;
    const float oldTime = p.time;
    float lo = 0, hi = 1;
    for (int i = first; i <= last; ++i) {
        const int k = key(i, oldTime);
        const auto& r = rails[i];
        if (k <= 0 || k + 1 >= (int) r.size()) {
            lo = hi = oldTime;
            break;
        }
        lo = jmax(lo, r[k - 1].time + gap);
        hi = jmin(hi, r[k + 1].time - gap);
    }
    time = lo <= hi ? jlimit(lo, hi, time) : oldTime;
    float delta = 0;
    if (!fixed(band)) {
        lo = at(first - 1, time).phase + gap - at(first, oldTime).phase;
        hi = at(last + 1, time).phase - gap - at(last, oldTime).phase;
        if (lo <= hi) {
            delta = jlimit(lo, hi, phase - p.phase);
        }
    }
    for (int i = first; i <= last; ++i) {
        const int k = key(i, oldTime);
        if (k >= 0) {
            rails[i][k].time = time;
            rails[i][k].phase += delta;
        }
    }
    if (!ordered(first, last)) {
        for (int i = first; i <= last; ++i) {
            const int k = key(i, time);
            if (k >= 0) {
                rails[i][k].time = oldTime;
                rails[i][k].phase -= delta;
            }
        }
        return oldTime;
    }
    return time;
}

void TailMesh::bend(int band, int index, Amaranth::ControlBend shape) {
    auto& a = rails[band][index];
    const auto previous = a.bend;
    a.bend = shape;
    if (paired(band)) {
        const int mate = pair + (band == pair);
        const int k = key(mate, a.time);
        auto& r = rails[mate];
        if (k >= 0 && k + 1 < (int) r.size() && r[k + 1].time == rails[band][index + 1].time) {
            const auto original = r[k].bend;
            r[k].bend = shape;
            if (!ordered(pair, pair + 1)) {
                a.bend = previous;
                r[k].bend = original;
            }
            return;
        }
    }
    if (!ordered(band, band)) {
        a.bend = previous;
    }
}

int TailMesh::insertPoint(float time, float phase, float db) {
    if (size() >= maxPoints || phase <= 0 || phase >= 1) {
        return -1;
    }
    int index = 1;
    while (index < size() && at(index, time).phase < phase) {
        ++index;
    }
    const float lo = at(index - 1, time).phase;
    const float hi = at(index, time).phase;
    if (phase - lo < gap || hi - phase < gap) {
        return -1;
    }
    const float amount = (phase - lo) / (hi - lo);
    std::set<float> times { time };
    for (int i : { index - 1, index }) {
        for (auto& p : rails[i]) {
            times.insert(p.time);
        }
    }
    if (times.size() > maxKeys) {
        return -1;
    }
    Rail r;
    for (float t : times) {
        const auto a = at(index - 1, t);
        const auto b = at(index, t);
        r.push_back({ t, jmap(amount, a.phase, b.phase), t == time ? db : jmap(amount, a.db, b.db) });
    }
    rails.insert(rails.begin() + index, std::move(r));
    if (!ordered(index, index)) {
        rails.erase(rails.begin() + index);
        return -1;
    }
    pair = -1;
    return index;
}

bool TailMesh::removePoint(int index) {
    if (index <= 0 || index >= size() - 1) {
        return false;
    }
    rails.erase(rails.begin() + index);
    pair = -1;
    return true;
}

}
