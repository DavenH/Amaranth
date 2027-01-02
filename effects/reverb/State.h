#pragma once

#include <UI/SignalPreview.h>

#include "../Processor.h"
#include "../TailEnvelope.h"
#include "SpectralMesh.h"

namespace Effects {

struct TailDesign {
    TailEnvelope curve;
    TailMesh mesh;
    Amaranth::ControlBend onset { { 0.26, 0.72 }, 0.12 };

    void save(ValueTree tree) const;
    static TailDesign load(ValueTree tree);
    bool operator==(const TailDesign& other) const;
};

struct TailTiming {
    float delay;
    float attack;
    std::array<float, 3> db;

    TailEnvelope resolved(const TailDesign& design, float length) const;
    static void store(TailDesign& design, TailEnvelope resolved);
    static String parameter(int anchor, int channel);
    static TailTiming read(const Processor& effect, int channel);
};

struct TailState {
    explicit TailState(Thread* worker = nullptr) : worker(worker) {}

    TailDesign channels[2];
    mutable CriticalSection lock;
    std::atomic<bool> linked { true };
    std::atomic<int> selected {};
    std::atomic<int> edits {};
    std::atomic<int> revision {};
    std::atomic<int> recall {};
    std::atomic<bool> visible {};
    std::atomic<bool> audition {};
    std::atomic<float> playhead { -1 };
    Amaranth::SignalPreview preview;
    Image map;

    void wake() const;
    void requestAudition();
    void changed();
    void restore(ValueTree tree);
    void save(ValueTree tree) const;
    void publish(Amaranth::SignalPreview images, Image colours);
    int side() const { return linked ? 0 : selected.load(); }
    TailDesign& current() { return channels[side()]; }

private:
    Thread* const worker;
};

std::unique_ptr<Component> createTailEditor(Processor& effect, TailState& state, Component& editor);

}
