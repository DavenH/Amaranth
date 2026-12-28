#include "WaveshaperTransfer.h"

#include <Array/VecOps.h>

#ifdef USE_ACCELERATE
#define VIMAGE_H
#include <Accelerate/Accelerate.h>
#endif

WaveshaperTransfer::WaveshaperTransfer() :
        table(tableResolution) {
    clearTable();
}

void WaveshaperTransfer::clearTable() {
    table.zero();
}

void WaveshaperTransfer::rasterizeFrom(const Rasterization::SamplerView& sampler, float padding) {
    const int halfRes = tableResolution / 2;
    const double delta = (1.0 - 2.0 * padding) / double(halfRes - 1);
    const double phase = padding + 0.5 * delta;

    Buffer<float> halfTable(table + halfRes, halfRes);
    sampler.samplePerfectly(delta, halfTable, phase);

    halfTable.add(-padding).mul(1.f / (1.f - 2.f * padding));

    VecOps::flip(halfTable, table.withSize(halfRes));
    table.withSize(halfRes).mul(-1.f);
}

void WaveshaperTransfer::applyLookup(Buffer<float> buffer) const {
  #ifdef USE_ACCELERATE
    const float scale = tableResolution - 1;
    const float offset = 0;
    vDSP_vtabi(buffer.get(), 1, &scale, &offset, table.get(), tableResolution, buffer.get(), 1, buffer.size());
  #else
    for (float& sample : buffer) {
        sample = lookup(sample);
    }
  #endif
}

void WaveshaperTransfer::process(Buffer<float> buffer, float preGain, float postGain) const {
    // Both lookup implementations clamp to the two table endpoints.
    buffer.mul(preGain * 0.5f).add(0.5f);
    applyLookup(buffer);
    buffer.mul(postGain);
}

float WaveshaperTransfer::lookup(float value) const {
    const float clipped = jlimit(0.f, 1.f, value);
    const float tablePosition = clipped * (tableResolution - 1);
    const int index = (int) tablePosition;
    const float remainder = tablePosition - (float) index;
    return (1.f - remainder) * table[index] + remainder * table[(index + 1) & (tableResolution - 1)];
}
