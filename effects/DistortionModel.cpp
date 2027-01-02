#include <Algo/AutoModeller.h>
#include <Audio/CycleDsp/IrModel.h>
#include <Curve/Rasterization/Rasterizer/PointListWaveformRasterizer.h>

#include "DistortionModel.h"

namespace Effects {

namespace {

constexpr float padding = 0.125f;
constexpr int maxSamples = 16384;

struct CurveTable {
    CurveTable() { Curve::calcTable(); }
    ~CurveTable() { Curve::deleteTable(); }
};

void prepareCurveTable() {
    static const CurveTable table;
}

class CurveRenderer {
public:
    Rasterization::SamplerView render(const Contour& points, bool shaper) {
        prepareCurveTable();
        using namespace Rasterization;
        RasterizationRequest request;
        request.cyclic = false;
        request.calcDepthDimensions = false;
        request.scalingMode = shaper ? PointScalingMode::Unipolar : PointScalingMode::Bipolar;
        std::vector<Intercept> intercepts;
        for (auto& p : points) {
            const float x = shaper ? jmap(p.x, padding, 1 - padding) : CycleDsp::irSampleDomainPosition(p.x);
            const float y = shaper ? jmap(p.y, padding, 1 - padding) : (p.y + 1) / 2;
            intercepts.emplace_back(x, y, nullptr, p.sharpness);
            intercepts.back().adjustedX = x;
        }
        rasterizer.renderWaveform(intercepts, request, PointListPaddingMode::Fx);
        return rasterizer.sampler();
    }

private:
    Rasterization::PointListWaveformRasterizer rasterizer;
};

ValueTree saveContour(const char* id, const Contour& points) {
    ValueTree tree(id);
    for (auto& p : points) {
        tree.appendChild(ValueTree("Knot", { {"x", p.x}, {"y", p.y}, {"sharp", p.sharpness} }), nullptr);
    }
    return tree;
}

bool loadContour(ValueTree tree, Contour& points, float minimum) {
    if (tree.getNumChildren() < 2 || tree.getNumChildren() > 64) {
        return false;
    }
    points.clear();
    for (auto node : tree) {
        Knot p { node["x"], node["y"], node["sharp"] };
        if (!(p.x >= 0 && p.x <= 1 && p.y >= minimum && p.y <= 1 && p.sharpness >= 0 && p.sharpness <= 1)
                || (!points.empty() && p.x - points.back().x < 0.0005f)) {
            return false;
        }
        points.push_back(p);
    }
    return points.front().x == 0 && points.back().x == 1;
}

bool valid(const Impulse& ir) {
    const int count = ir.audio.getNumSamples();
    const auto* samples = ir.audio.getReadPointer(0);
    return ir.rate >= 8000 && ir.rate <= 384000 && count > 0 && count <= maxSamples
            && std::all_of(samples, samples + count, [](float x) { return std::isfinite(x); })
            && ir.audio.getMagnitude(0, count) > 1.e-7f;
}

}

void DistortionModel::bodyPreview(Buffer<float> samples) const {
    CurveRenderer renderer;
    const double delta = (1. - CycleDsp::irDomainPadding) / (samples.size() - 1);
    renderer.render(body, false).sampleWithInterval(samples, delta, (double) CycleDsp::irDomainPadding);
}

void DistortionModel::transfer(WaveshaperTransfer& table) const {
    CurveRenderer renderer;
    table.rasterizeFrom(renderer.render(shape, true), padding);
}

int DistortionModel::samples(int index) {
    return CycleDsp::irImpulseLength(index / 7.);
}

StringArray DistortionModel::lengths() {
    StringArray names;
    for (int index = 0; index < 8; ++index) {
        names.add(String(samples(index)) + " smp");
    }
    return names;
}

bool DistortionModel::fit(int length) {
    if (!imported) {
        return false;
    }
    ScopedAlloc<float> input(length);
    input.zero();
    const int count = jmin(length, imported->audio.getNumSamples());
    FloatVectorOperations::copy(input.get(), imported->audio.getReadPointer(0), count);
    const float peak = imported->audio.getMagnitude(0, count);
    if (peak < 1.e-7f) {
        return false;
    }
    input.mul(0.7f / peak);
    prepareCurveTable();
    AutoModeller modeller;
    const float start = CycleDsp::irDomainPadding;
    const auto points = modeller.modelToIntercepts(input, false, start, 0.1f, 64);
    if (points.size() < 2) {
        return false;
    }
    Contour result;
    for (const auto& point : points) {
        const float x = (point.x - start) / (1.f - start);
        if ((result.empty() || x >= result.back().x + 0.001f) && x <= 0.999f) {
            result.push_back({ x, jlimit(-1.f, 1.f, point.y), point.shp });
        }
    }
    if (result.empty()) {
        return false;
    }
    result.front().x = 0;
    if (result.back().x < 0.999f && result.size() < 64) {
        result.push_back({ 1, input[length - 1] });
    } else {
        result.back().x = 1;
    }
    body = std::move(result);
    modelled = true;
    return true;
}

void DistortionModel::impulse(Impulse& result, int length, float cut, std::vector<float>* responseDb) const {
    const int size = nextPowerOfTwo(jmax(length, 2048));
    result.rate = imported ? imported->rate : 48000;
    ScopedAlloc<float> raw(size), levels(size / 2);
    raw.zero();
    if (direct()) {
        const int count = jmin(length, imported->audio.getNumSamples());
        FloatVectorOperations::copy(raw.get(), imported->audio.getReadPointer(0), count);
    } else {
        CurveRenderer renderer;
        const auto sampler = renderer.render(body, false);
        FirDecimator down(8);
        ScopedAlloc<float> scratch(length * 2);
        down.setOversampleFactor(2);
        down.setMemoryBuffer(scratch);
        CycleDsp::rasterizeIrImpulse(sampler, raw.withSize(length), down, CycleDsp::irDomainPadding);
    }
    result.audio.setSize(1, length);
    Transform fft;
    fft.allocate(size, Transform::DivFwdByN, true);
    CycleDsp::buildIrPrefilterLevels(levels, CycleDsp::irPrefilterValueForFrequency(cut, result.rate));
    ScopedAlloc<float> filtered(size);
    CycleDsp::applyIrFrequencyPrefilter(raw, filtered, levels, cut > 0, fft);
    if (size > length) {
        // The filter has finer bin spacing than a short IR. Measure the
        // actual, trimmed kernel before deriving gain and the response.
        filtered.section(length, size - length).zero();
        if (cut > 0) {
            auto window = filtered.withSize(length);
            window.add(-window.mean());
        }
        fft.setRemovesOffset(false);
        fft.forward(filtered);
    }
    // Reference the strongest bin so switching models cannot introduce a large resonant boost.
    const float peak = jmax(1.e-6f, fft.getMagnitudes().max() * size, std::abs(filtered.sum()));
    result.audio.copyFrom(0, 0, filtered.get(), length, 1.f / peak);
    result.displayPeak = result.audio.getMagnitude(0, length);
    gain.apply(result.audio);
    if (responseDb) {
        float scale = size / peak;
        if (!gain.unity()) {
            FloatVectorOperations::copy(filtered.get(), result.audio.getReadPointer(0), length);
            fft.setRemovesOffset(false);
            fft.forward(filtered);
            scale = (float) size;
        }
        auto magnitudes = fft.getMagnitudes();
        magnitudes.mul(scale).threshLT(Decibels::decibelsToGain(-48.f)).ln().mul(20.f / std::log(10.f));
        responseDb->assign(magnitudes.get(), magnitudes.get() + magnitudes.size());
    }
}

bool DistortionModel::importFile(const File& file) {
    AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> reader(formats.createReaderFor(file));
    if (!reader || reader->lengthInSamples <= 0) {
        return false;
    }
    auto ir = std::make_shared<Impulse>();
    const int frames = (int) jmin<int64>(maxSamples, reader->lengthInSamples);
    ir->fileName = file.getFileName();
    ir->rate = reader->sampleRate;
    ir->audio.setSize(1, frames);
    if (!reader->read(&ir->audio, 0, frames, 0, true, true) || !valid(*ir)) {
        return false;
    }
    ir->audio.applyGain(1.f / ir->audio.getMagnitude(0, frames));
    imported = ir;
    modelled = false;
    gain = TailEnvelope::flat();
    return true;
}

ValueTree DistortionModel::save() const {
    ValueTree tree("Distortion");
    tree.appendChild(gain.save(), nullptr);
    tree.appendChild(saveContour("Shape", shape), nullptr);
    tree.appendChild(saveContour("Body", body), nullptr);
    if (imported) {
        MemoryBlock data(imported->audio.getReadPointer(0), imported->audio.getNumSamples() * sizeof(float));
        tree.setProperty("fileName", imported->fileName, nullptr);
        tree.setProperty("modelled", modelled, nullptr);
        tree.setProperty("samples", data.toBase64Encoding(), nullptr);
        tree.setProperty("rate", imported->rate, nullptr);
    }
    return tree;
}

DistortionModel DistortionModel::load(const ValueTree& tree) {
    DistortionModel model;
    model.gain = TailEnvelope::load(tree.getChildWithName("Tail"), TailEnvelope::flat());
    model.gain.mode = TailEnvelope::Mode::Log;
    if (!loadContour(tree.getChildWithName("Shape"), model.shape, 0) || model.shape.front().y != 0
            || !loadContour(tree.getChildWithName("Body"), model.body, -1)) {
        return {};
    }
    if (tree.hasProperty("samples")) {
        MemoryBlock data;
        const String encoded = tree["samples"].toString();
        const int bytes = encoded.upToFirstOccurrenceOf(".", false, false).getIntValue();
        if (bytes <= 0 || bytes > maxSamples * (int) sizeof(float) || bytes % sizeof(float)
                || !data.fromBase64Encoding(encoded) || data.getSize() != (size_t) bytes) {
            return {};
        }
        auto ir = std::make_shared<Impulse>();
        ir->fileName = tree["fileName"].toString();
        ir->rate = tree["rate"];
        ir->audio.setSize(1, bytes / sizeof(float));
        std::memcpy(ir->audio.getWritePointer(0), data.getData(), data.getSize());
        if (!valid(*ir)) {
            return {};
        }
        model.imported = ir;
        model.modelled = tree["modelled"];
    }
    return model;
}

TailEnvelope DistortionState::gain() const {
    const ScopedLock guard(lock);
    return model.gain;
}

void DistortionState::replaceGain(TailEnvelope gain) {
    const ScopedLock guard(lock);
    model.gain = std::move(gain);
    ++edits;
}

DistortionModel DistortionState::snapshot() const {
    const ScopedLock guard(lock);
    return model;
}

void DistortionState::replace(DistortionModel next) {
    const ScopedLock guard(lock);
    model = std::move(next);
    ++edits;
}

}
