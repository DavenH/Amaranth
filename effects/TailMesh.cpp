#include <Curve/Rasterization/Rasterizer/TrilinearMeshRasterizer.h>

#include "TailMesh.h"

namespace Effects {

using namespace juce;

namespace {

struct CurveTable {
    CurveTable() { Curve::calcTable(); }
    ~CurveTable() { Curve::deleteTable(); }
};

class Surface {
public:
    explicit Surface(const TailMesh& model) {
        static const CurveTable table;
        const auto& slices = model.slices;
        for (size_t i = 1; i < slices.size(); ++i) {
            for (int band = 0; band < TailMesh::bands; ++band) {
                auto* cube = new VertCube(&mesh);
                mesh.addCube(cube);
                cube->initLine({ 0, 0, 0 }, (float) band / (TailMesh::bands - 1), 0.5f);
                for (int pole = 0; pole < 2; ++pole) {
                    const auto& slice = slices[i - 1 + pole];
                    auto face = cube->getFace(Vertex::Time, pole);
                    for (int j = 0; j < face.size(); ++j) {
                        (*face[j])[Vertex::Curve] = slice.sharpness[band];
                        (*face[j])[Vertex::Time] = slice.time;
                        (*face[j])[Vertex::Amp] = 0.5f + slice.db[band] / (2 * TailMesh::range);
                    }
                }
            }
        }
    }

    ~Surface() { mesh.destroy(); }

    void sample(float time, Buffer<float> positions, Buffer<float> db) {
        Rasterization::RasterizationRequest request;
        request.dimensionCount = 1;
        request.morph = MorphPosition(time, 0, 0);
        request.cyclic = false;
        request.calcDepthDimensions = false;
        request.prepareIntegrals = false;
        request.scalingMode = Rasterization::PointScalingMode::Bipolar;
        rasterizer.renderWaveform({ mesh, request });
        rasterizer.sampler().sampleAtIntervals(positions, db);
        db.mul(TailMesh::range);
    }

private:
    Mesh mesh;
    Rasterization::TrilinearMeshRasterizer rasterizer;
};

}

int TailMesh::selectOrInsert(float time, float tolerance, bool insert) {
    for (int i = 0; i < (int) slices.size(); ++i) {
        if (std::abs(slices[i].time - time) <= tolerance) {
            return i;
        }
        if (slices[i].time > time) {
            if (i == 0 || !insert || slices.size() >= maxSlices) {
                return -1;
            }
            const auto& left = slices[i - 1];
            const auto& right = slices[i];
            Slice next { time };
            const float amount = (time - left.time) / (right.time - left.time);
            for (int j = 0; j < bands; ++j) {
                next.db[j] = jmap(amount, left.db[j], right.db[j]);
                next.sharpness[j] = jmap(amount, left.sharpness[j], right.sharpness[j]);
            }
            slices.insert(slices.begin() + i, next);
            return i;
        }
    }
    return -1;
}

void TailMesh::response(float time, float* db, int count) const {
    ScopedAlloc<float> positions(count);
    positions.ramp(0, 1.f / (count - 1));
    Surface(*this).sample(time, positions, { db, count });
}

void TailMesh::apply(AudioBuffer<float>& impulse, double sampleRate) const {
    if (std::all_of(slices.begin(), slices.end(), [](const auto& slice) {
        return std::all_of(slice.db.begin(), slice.db.end(), [](float db) { return db == 0; });
    })) {
        return;
    }

    Surface surface(*this);
    constexpr int order = 11;
    constexpr int size = 1 << order;
    constexpr int hop = size / 4;
    constexpr int bins = size / 2 + 1;
    const int frames = impulse.getNumSamples();
    AudioBuffer<float> output(impulse.getNumChannels(), frames);
    output.clear();
    dsp::FFT fft(order);
    ScopedAlloc<float> window(size + 1), work(2 * size), positions(bins), gain(bins), complexGains(2 * bins);
    // Four shifted squared periodic Hann windows sum to 3/2, including at padded edges.
    dsp::WindowingFunction<float>::fillWindowingTables(window.get(), size + 1, dsp::WindowingFunction<float>::hann, false);
    window.mul(std::sqrt(2.f / 3));
    positions.ramp(0, (float) (sampleRate / (size * firstHz)));
    positions.threshLT(1.f).ln().mul(1.f / ((bands - 1) * std::log(2.f))).threshGT(1.f);

    for (int start = hop - size; start < frames; start += hop) {
        const int offset = jmax(0, -start);
        const int begin = start + offset;
        const int count = jmin(size - offset, frames - begin);
        const float time = jlimit(0.f, 1.f, (start + size / 2.f) / frames);
        surface.sample(time, positions, gain);
        gain.mul(std::log(10.f) / 20.f).exp();
        for (int bin = 0; bin < bins; ++bin) {
            complexGains[2 * bin] = complexGains[2 * bin + 1] = gain[bin];
        }
        for (int ch = 0; ch < impulse.getNumChannels(); ++ch) {
            work.zero();
            Buffer<float>(impulse, ch).section(begin, count).copyTo(work.section(offset, count));
            work.withSize(size).mul(window.withSize(size));
            fft.performRealOnlyForwardTransform(work.get(), true);
            work.withSize(2 * bins).mul(complexGains);
            fft.performRealOnlyInverseTransform(work.get());
            Buffer<float>(output, ch).section(begin, count).addProduct(work.section(offset, count), window.section(offset, count));
        }
    }
    impulse = std::move(output);
}

ValueTree TailMesh::save() const {
    ValueTree tree("TailMesh");
    for (const auto& slice : slices) {
        ValueTree item("Slice", { { "time", slice.time } });
        for (int i = 0; i < bands; ++i) {
            item.appendChild(ValueTree("Band", { { "db", slice.db[i] },
                    { "sharpness", slice.sharpness[i] } }), nullptr);
        }
        tree.appendChild(item, nullptr);
    }
    return tree;
}

TailMesh TailMesh::load(const ValueTree& tree) {
    if (tree.getNumChildren() < 2 || tree.getNumChildren() > maxSlices) {
        return {};
    }
    TailMesh result;
    result.slices.clear();
    for (auto item : tree) {
        const float t = item["time"];
        if (!item.hasType("Slice") || !item.hasProperty("time") || item.getNumChildren() != bands
                || !(t >= 0 && t <= 1) || (!result.slices.empty() && t - result.slices.back().time < 0.01f)) {
            return {};
        }
        Slice slice { t };
        for (int i = 0; i < bands; ++i) {
            auto band = item.getChild(i);
            const float db = band["db"];
            if (!band.hasType("Band") || !band.hasProperty("db") || !(db >= -range && db <= range)) {
                return {};
            }
            slice.db[i] = db;
            const float sharpness = band.getProperty("sharpness", slice.sharpness[i]);
            if (!(sharpness >= 0 && sharpness <= 1)) {
                return {};
            }
            slice.sharpness[i] = sharpness;
        }
        result.slices.push_back(slice);
    }
    if (result.slices.front().time != 0 || result.slices.back().time != 1) {
        return {};
    }
    return result;
}

}
