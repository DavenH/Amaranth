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

class CurveRenderer {
public:
    Rasterization::SamplerView render(const Contour& points, bool shaper) {
        static const CurveTable table;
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

int DistortionModel::length() const {
    return imported ? imported->audio.getNumSamples() : CycleDsp::irImpulseLength(0);
}

void DistortionModel::impulse(Impulse& result, float cut, std::vector<float>* responseDb) const {
    const int length = this->length();
    const int size = nextPowerOfTwo(jmax(length, 2048));
    result.rate = imported ? imported->rate : 48000;
    CurveRenderer renderer;
    const auto sampler = renderer.render(body, false);
    ScopedAlloc<float> raw(size), levels(size / 2);
    raw.zero();
    if (imported) {
        const double delta = (1. - CycleDsp::irDomainPadding) / jmax(1, length - 1);
        sampler.sampleWithInterval(raw.withSize(length), delta, (double) CycleDsp::irDomainPadding);
        FloatVectorOperations::multiply(raw.get(), imported->audio.getReadPointer(0), length);
    } else {
        Oversampler down(8);
        ScopedAlloc<float> scratch(length * 2);
        down.setOversampleFactor(2);
        down.setMemoryBuffer(scratch);
        CycleDsp::rasterizeIrImpulse(sampler, raw.withSize(length), down, CycleDsp::irDomainPadding);
    }
    result.audio.setSize(1, size);
    Transform fft;
    fft.allocate(size, Transform::DivFwdByN, true);
    CycleDsp::buildIrPrefilterLevels(levels, CycleDsp::irPrefilterValueForFrequency(cut, result.rate));
    Buffer<float> filtered(result.audio, 0);
    CycleDsp::applyIrFrequencyPrefilter(raw, filtered, levels, cut > 0, fft);
    // Reference the strongest bin so switching models cannot introduce a large resonant boost.
    const float peak = jmax(1.e-6f, fft.getMagnitudes().max() * size, std::abs(filtered.sum()));
    filtered.mul(1.f / peak);
    if (responseDb) {
        auto magnitudes = fft.getMagnitudes();
        magnitudes.mul(size / peak).threshLT(Decibels::decibelsToGain(-48.f)).ln().mul(20.f / std::log(10.f));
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
    ir->rate = reader->sampleRate;
    ir->audio.setSize(1, frames);
    if (!reader->read(&ir->audio, 0, frames, 0, true, true) || !valid(*ir)) {
        return false;
    }
    ir->audio.applyGain(1.f / ir->audio.getMagnitude(0, frames));
    imported = ir;
    body = { { 0, 1 }, { 0.5f, 1 }, { 1, 1 } };
    return true;
}

ValueTree DistortionModel::save() const {
    ValueTree tree("Distortion");
    tree.appendChild(saveContour("Shape", shape), nullptr);
    tree.appendChild(saveContour("Body", body), nullptr);
    if (imported) {
        MemoryBlock data(imported->audio.getReadPointer(0), imported->audio.getNumSamples() * sizeof(float));
        tree.setProperty("samples", data.toBase64Encoding(), nullptr);
        tree.setProperty("rate", imported->rate, nullptr);
    }
    return tree;
}

DistortionModel DistortionModel::load(const ValueTree& tree) {
    DistortionModel model;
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
        ir->rate = tree["rate"];
        ir->audio.setSize(1, bytes / sizeof(float));
        std::memcpy(ir->audio.getWritePointer(0), data.getData(), data.getSize());
        if (!valid(*ir)) {
            return {};
        }
        model.imported = ir;
    }
    return model;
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
