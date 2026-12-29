#pragma once

#include <array>
#include <list>
#include <map>

#include "Algo/StreamingStft.h"
#include "Algo/WaveformDensity.h"

namespace Amaranth {

// Cycle's coverage mask may sample the opaque zero stop. Histories reserve
// index zero for empty pixels when preparing their own display tables.
using DensityColours = std::array<juce::PixelARGB, 512>;
const DensityColours& softAlumColours();

enum class WaveformRamp { SoftAlum, BurntAlum };

class SignalHistory {
public:
    // Timed columns wait for their pass. Earlier loop passes finish, while a
    // seek abandons any queued data before firstPass. Untimed writes are immediate.
    void present(juce::uint64 firstPass, juce::uint64 pass, juce::int64 sample);
    void setCurrentRevision(juce::uint64 revision, juce::uint64 firstPass = 0);
    void releaseImage();
    void setLightBackground(bool light);
    // Returns changed x intervals in the cached image, including expired history.
    juce::RectangleList<int> update(double firstSample, double samplesPerPixel, int width);
    const juce::Image& image() const { return raster; }

protected:
    enum class Plot { Spectrum, Waveform };
    SignalHistory(const StreamingStft& stream, int rows, int columns, Plot plot,
            WaveformRamp ramp = WaveformRamp::SoftAlum);
    struct Column {
        juce::int64 start;
        juce::int64 end;
        juce::uint64 revision, pass;
        std::vector<juce::uint16> levels;
        // Only waveform columns retain geometry. Replaying an interval can trim either edge.
        juce::int64 sourceStart;
        std::vector<juce::uint8> traces;
    };
    Column& append(juce::int64 end, juce::uint64 revision, juce::uint64 pass);

private:
    using Columns = std::list<Column>;
    using Timeline = std::map<juce::int64, Columns::iterator>;

    void accumulate(const Column& column, double left, double right);
    void blendHeat(Timeline::const_iterator first, double centre);

    void commit(juce::int64 end);
    void trimOverlap(juce::int64 start, juce::int64 end);
    void invalidate(juce::int64 start, juce::int64 end);
    void render(juce::Rectangle<int> area);

    const Plot plot;
    const WaveformRamp waveformRamp;
    bool lightBackground = false;
    const int rows;
    const int capacity;
    const int hop;
    const int centreOffset;
    // Keep write order independent of time order so a seek never evicts an entire pass.
    Columns pending, written;
    Timeline timeline;
    juce::RectangleList<int> dirty;
    std::vector<juce::uint16> peak;
    juce::Image raster;
    juce::uint64 currentRevision = 0;
    juce::uint64 firstCurrentPass = 0;
    double origin = 0.;
    double scale = 0.;
};

class SpectrumHistory : public SignalHistory {
public:
    struct Settings {
        int rows = 72;
        int columns = 4096;
        float lowHz = 31.f;
        float highHz = 20000.f;
        float rangeDb = 84.f;
    };

    SpectrumHistory(const StreamingStft& stream, double sampleRate, Settings settings);

    // A transport reset invalidates FFT overlap, but previously heard intervals remain valid.
    void write(juce::int64 end, Buffer<float> power, juce::uint64 revision = 0, juce::uint64 pass = 0);

private:
    const Settings settings;
    std::vector<juce::Range<int>> bands;
    ScopedAlloc<float> levels;
};

class WaveformHistory : public SignalHistory {
public:
    explicit WaveformHistory(const StreamingStft& stream, int rows = 47, int columns = 4096,
            WaveformRamp ramp = WaveformRamp::SoftAlum);
    void write(juce::int64 end, StreamingStft& stream);

private:
    WaveformDensity coverage;
    PairedWaveformDensity density;
    ScopedAlloc<float> heat;
};

}
