#include <Audio/CycleDsp/ReverbKernel.h>

#include "Impulse.h"

namespace Effects {

void TailImpulse::render(AudioBuffer<float>& output, double rate, float seconds, unsigned seed,
        float highPass, const TailDesign (&designs)[2], const TailTiming (&timing)[2], bool linked) {
    const int frames = 256 * (int) std::ceil(rate * seconds / 256);
    const bool rebuild = noise.getNumSamples() != frames || seed != variation || lowCut != highPass;
    if (rebuild) {
        noise.setSize(2, frames);
        filtered.setSize(2, frames);
        CycleDsp::buildReverbKernel({ 0, 0, highPass, false, false },
                Buffer<float>(noise, 0), Buffer<float>(noise, 1), seed);
        variation = seed;
        lowCut = highPass;
    }

    // A linked mesh evaluates each cross section once for both channels.
    for (int c = 0; c < (linked ? 1 : 2); ++c) {
        const auto& mesh = designs[c].mesh;
        if (rebuild || rate != sampleRate || rails[c] != mesh.rails || (linked && rails[1] != mesh.rails)) {
            for (int ch = c; ch < (linked ? 2 : c + 1); ++ch) {
                filtered.copyFrom(ch, 0, noise, ch, 0, frames);
                rails[ch] = mesh.rails;
            }
            AudioBuffer<float> target(filtered.getArrayOfWritePointers() + c, linked ? 2 : 1, frames);
            mesh.apply(target, rate);
        }
    }
    sampleRate = rate;

    output.makeCopyOf(filtered, true);
    for (int c = 0; c < (linked ? 1 : 2); ++c) {
        AudioBuffer<float> target(output.getArrayOfWritePointers() + c, linked ? 2 : 1, frames);
        timing[c].resolved(designs[c], seconds).apply(target);
    }
}

}
