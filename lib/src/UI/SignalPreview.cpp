#include "SignalPreview.h"

#include "UI/SpectrumHistory.h"

namespace Amaranth {

using namespace juce;

SignalPreview SignalPreview::render(const AudioBuffer<float>& audio, double rate, int width, int rows) {
    const int frames = audio.getNumSamples();
    if (frames == 0 || audio.getNumChannels() == 0 || width < 1 || rows < 1 || rate < 100) {
        return {};
    }
    const int size = frames < 16384 ? 512 : 2048;
    const int hop = jlimit(16, size / 2, nextPowerOfTwo(jmax(1, frames / width)));
    const int columns = (frames + hop - 1) / hop;
    StreamingStft stream(size, hop, StreamingStft::Start::PadLeft);
    SpectrumHistory spectrum(stream, rate, { rows, columns, 31.f, 20000.f, 96.f });
    WaveformHistory waveform(stream, jmin(rows, 256), columns, WaveformRamp::BurntAlum);

    // Drain each chunk well below FIFO capacity, padding a final partial centre hop.
    auto input = std::make_unique<StftInput>();
    const float gain = 0.97f / jmax(1.e-10f, audio.getMagnitude(0, frames));
    const int total = columns * hop + (size - hop) / 2;
    AudioBuffer<float> chunk(2, 8192);
    for (int start = 0; start < total; start += 8192) {
        const int count = jmin(8192, total - start);
        chunk.clear();
        for (int ch = 0; ch < 2 && start < frames; ++ch) {
            chunk.copyFrom(ch, 0, audio.getReadPointer(jmin(ch, audio.getNumChannels() - 1), start),
                    jmin(count, frames - start), gain);
        }
        AudioBuffer<float> block(chunk.getArrayOfWritePointers(), 2, count);
        input->push(block, start);
        stream.drain(*input, [&](int64 end, Buffer<float> power, bool) {
            waveform.write(end, stream);
            spectrum.write(end, power);
        });
    }
    waveform.update(0, (double) frames / width, width);
    spectrum.update(0, (double) frames / width, width);
    return { waveform.image(), spectrum.image() };
}

}
