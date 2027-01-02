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
            for (size_t band = 0; band < slices[i].points.size(); ++band) {
                auto* cube = new VertCube(&mesh);
                mesh.addCube(cube);
                cube->initLine({ 0, 0, 0 }, slices[i].points[band].phase, 0.5f);
                for (int pole = 0; pole < 2; ++pole) {
                    const auto& slice = slices[i - 1 + pole];
                    const auto& point = slice.points[band];
                    auto face = cube->getFace(Vertex::Time, pole);
                    for (int j = 0; j < face.size(); ++j) {
                        (*face[j])[Vertex::Phase] = point.phase;
                        (*face[j])[Vertex::Curve] = point.sharpness;
                        (*face[j])[Vertex::Time] = slice.time;
                        (*face[j])[Vertex::Amp] = 0.5f + point.db / (2 * TailMesh::range);
                    }
                }
            }
        }
    }

    ~Surface() { mesh.destroy(); }

    const Rasterization::RenderResult& sample(float time, Buffer<float> positions, Buffer<float> db) {
        Rasterization::RasterizationRequest request;
        request.dimensionCount = 1;
        request.morph = MorphPosition(time, 0, 0);
        request.cyclic = false;
        request.calcDepthDimensions = false;
        request.prepareIntegrals = false;
        request.scalingMode = Rasterization::PointScalingMode::Bipolar;
        const auto& geometry = rasterizer.renderWaveform({ mesh, request });
        rasterizer.sampler().sampleAtIntervals(positions, db);
        db.mul(TailMesh::range);
        return geometry;
    }

private:
    Mesh mesh;
    Rasterization::TrilinearMeshRasterizer rasterizer;
};

}

TailMesh::TailMesh() {
    for (float time : { 0.f, 0.5f, 1.f }) {
        Slice slice { time };
        for (int i = 0; i <= octaves; ++i) {
            slice.points.push_back({ (float) i / octaves });
        }
        slices.push_back(std::move(slice));
    }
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
            for (size_t j = 0; j < left.points.size(); ++j) {
                const auto& a = left.points[j];
                const auto& b = right.points[j];
                next.points.push_back({ jmap(amount, a.phase, b.phase), jmap(amount, a.db, b.db),
                        jmap(amount, a.sharpness, b.sharpness) });
            }
            slices.insert(slices.begin() + i, next);
            return i;
        }
    }
    return -1;
}

int TailMesh::insertPoint(int slice, float phase, float db) {
    const auto& row = slices[slice].points;
    if (row.size() >= maxPoints || phase <= 0 || phase >= 1) {
        return -1;
    }
    int index = 1;
    while (row[index].phase < phase) {
        ++index;
    }
    const float amount = (phase - row[index - 1].phase) / (row[index].phase - row[index - 1].phase);
    // Split the same span on every time face to keep the mesh connected.
    for (auto& s : slices) {
        const float width = s.points[index].phase - s.points[index - 1].phase;
        if (width * jmin(amount, 1 - amount) < 0.001f) {
            return -1;
        }
    }
    for (auto& s : slices) {
        const auto& a = s.points[index - 1];
        const auto& b = s.points[index];
        const Pole pole { jmap(amount, a.phase, b.phase), jmap(amount, a.db, b.db) };
        s.points.insert(s.points.begin() + index, pole);
    }
    slices[slice].points[index].db = db;
    return index;
}

bool TailMesh::removePoint(int index) {
    if (index <= 0 || index + 1 >= (int) slices.front().points.size()) {
        return false;
    }
    for (auto& slice : slices) {
        slice.points.erase(slice.points.begin() + index);
    }
    return true;
}

void TailMesh::response(float time, float* db, int count, std::vector<float>& curveScales) const {
    ScopedAlloc<float> positions(count);
    positions.ramp(0, 1.f / (count - 1));
    Surface surface(*this);
    const auto& result = surface.sample(time, positions, { db, count });
    curveScales.clear();
    for (size_t i = 0; i < slices.front().points.size(); ++i) {
        const size_t index = i + result.paddingSize;
        curveScales.push_back(index < result.curves.size() ? result.curves[index].tp.scaleY : 1.f);
    }
}

void TailMesh::apply(AudioBuffer<float>& impulse, double sampleRate) const {
    if (std::all_of(slices.begin(), slices.end(), [](const auto& slice) {
        return std::all_of(slice.points.begin(), slice.points.end(), [](auto& p) { return p.db == 0; });
    })) {
        return;
    }

    Surface surface(*this);
    constexpr int order = 11;
    constexpr int size = 1 << order;
    constexpr int hop = size / 8;
    constexpr int bins = size / 2 + 1;
    const int frames = impulse.getNumSamples();
    AudioBuffer<float> output(impulse.getNumChannels(), frames);
    output.clear();
    dsp::FFT fft(order);
    ScopedAlloc<float> window(size + 1), work(2 * size), positions(bins), gain(bins), complexGains(2 * bins);
    // The sum of squared periodic Hann windows is 3/8 times the overlap count.
    dsp::WindowingFunction<float>::fillWindowingTables(window.get(), size + 1, dsp::WindowingFunction<float>::hann, false);
    window.mul(std::sqrt(8.f * hop / (3 * size)));
    positions.ramp(0, (float) (sampleRate / (size * firstHz)));
    positions.threshLT(1.f).ln().mul(1.f / (octaves * std::log(2.f))).threshGT(1.f);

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
        for (const auto& point : slice.points) {
            item.appendChild(ValueTree("Band", { { "db", point.db }, { "phase", point.phase },
                    { "sharpness", point.sharpness } }), nullptr);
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
    const int bands = tree.getChild(0).getNumChildren();
    if (bands < 2 || bands > maxPoints) {
        return {};
    }
    result.slices.clear();
    for (auto item : tree) {
        const float t = item["time"];
        if (!item.hasType("Slice") || !item.hasProperty("time") || item.getNumChildren() != bands
                || !(t >= 0 && t <= 1) || (!result.slices.empty() && t - result.slices.back().time < 0.009f)) {
            return {};
        }
        Slice slice { t };
        for (int i = 0; i < bands; ++i) {
            auto band = item.getChild(i);
            const float db = band["db"];
            if (!band.hasType("Band") || !band.hasProperty("db") || !(db >= -range && db <= range)) {
                return {};
            }
            const float phase = band.getProperty("phase", (float) i / (bands - 1));
            const float sharpness = band["sharpness"];
            if (!(sharpness >= 0 && sharpness <= 1) || !(phase >= 0 && phase <= 1)
                    || (i > 0 && phase - slice.points.back().phase < 0.0005f)) {
                return {};
            }
            slice.points.push_back({ phase, db, sharpness });
        }
        if (slice.points.front().phase != 0 || slice.points.back().phase != 1) {
            return {};
        }
        result.slices.push_back(slice);
    }
    if (result.slices.front().time != 0 || result.slices.back().time != 1) {
        return {};
    }
    return result;
}

}
