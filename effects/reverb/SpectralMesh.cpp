#include <Curve/Rasterization/Rasterizer/TrilinearMeshRasterizer.h>

#include "SpectralMesh.h"

namespace Effects {

using namespace juce;

namespace {

struct CurveTable {
    CurveTable() { Curve::calcTable(); }
    ~CurveTable() { Curve::deleteTable(); }
};

class Surface {
public:
    explicit Surface(const TailMesh& source) : model(source) {
        static const CurveTable table;
        for (int i = 0; i < model.size(); ++i) {
            mesh.addCube(new VertCube(&mesh));
        }
    }

    ~Surface() { mesh.destroy(); }

    const Rasterization::RenderResult& sample(float time, Buffer<float> positions, Buffer<float> db) {
        // Evaluate each time rail independently, then rasterize the resulting
        // frequency slice with Cycle's vertex sharpness and padding.
        float minimum = 0;
        for (int i = 0; i < model.size(); ++i) {
            const auto p = model.at(i, time);
            const float maximum = 1 - (model.size() - 1 - i) * TailMesh::gap;
            const float phase = jmin(maximum, jmax(minimum, p.phase));
            mesh.getCubes()[i]->initLine({ 0, 0, 0 }, phase, 0.5f + p.db / (2 * TailMesh::range), p.sharpness);
            minimum = phase + TailMesh::gap;
        }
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
    const TailMesh& model;
    Mesh mesh;
    Rasterization::TrilinearMeshRasterizer rasterizer;
};

}

void TailMesh::response(float time, float* db, int count, std::vector<float>& curveScales) const {
    ScopedAlloc<float> positions(count);
    positions.ramp(0, 1.f / (count - 1));
    Surface surface(*this);
    const auto& result = surface.sample(time, positions, { db, count });
    curveScales.clear();
    for (size_t i = 0; i < rails.size(); ++i) {
        const size_t index = i + result.paddingSize;
        curveScales.push_back(index < result.curves.size() ? result.curves[index].tp.scaleY : 1.f);
    }
}

void TailMesh::apply(AudioBuffer<float>& impulse, double sampleRate) const {
    if (std::all_of(rails.begin(), rails.end(), [](const auto& rail) {
        return std::all_of(rail.begin(), rail.end(), [](auto& p) { return p.db == 0; });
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
    for (int ch = 0; ch < impulse.getNumChannels(); ++ch) {
        impulse.copyFrom(ch, 0, output, ch, 0, frames);
    }
}

Image TailMesh::map() const {
    constexpr int width = 260, height = 128;
    Image image(Image::RGB, width, height, false, SoftwareImageType());
    Image::BitmapData pixels(image, Image::BitmapData::writeOnly);
    Surface surface(*this);
    ScopedAlloc<float> positions(height), db(height);
    positions.ramp(0, 1.f / (height - 1));
    const Colour base(0xff12181f), boost(0xff945630), cut(0xff2b507a);
    for (int i = 0; i < width; ++i) {
        surface.sample((float) i / (width - 1), positions, db);
        for (int j = 0; j < height; ++j) {
            const auto colour = db[j] > 0 ? base.interpolatedWith(boost, db[j] / 10)
                                          : base.interpolatedWith(cut, -db[j] / range);
            pixels.setPixelColour(i, height - j - 1, colour);
        }
    }
    return image;
}

ValueTree TailMesh::save() const {
    ValueTree tree("TailMesh", { { "pair", pair } });
    for (const auto& rail : rails) {
        ValueTree item("Rail");
        for (const auto& p : rail) {
            item.appendChild(ValueTree("Band", { { "db", p.db }, { "phase", p.phase }, { "time", p.time },
                    { "sharpness", p.sharpness }, { "x", p.bend.elbow.x }, { "y", p.bend.elbow.y },
                    { "weight", p.bend.weight }, { "bend", p.bend.sharpness } }), nullptr);
        }
        tree.appendChild(item, nullptr);
    }
    return tree;
}

TailMesh TailMesh::load(const ValueTree& tree) {
    const bool old = tree.getChild(0).hasType("Slice");
    const int count = old ? tree.getChild(0).getNumChildren() : tree.getNumChildren();
    if (count < 2 || count > maxPoints) {
        return {};
    }
    TailMesh result;
    result.rails.clear();
    for (int i = 0; i < count; ++i) {
        const int keys = old ? tree.getNumChildren() : tree.getChild(i).getNumChildren();
        if (keys < 2 || keys > maxKeys) {
            return {};
        }
        Rail rail;
        for (int j = 0; j < keys; ++j) {
            const auto item = tree.getChild(old ? j : i);
            const auto band = item.getChild(old ? i : j);
            const float time = (old ? item : band).getProperty("time", -1);
            const float phase = band.getProperty("phase", (float) i / (count - 1));
            const float db = band.getProperty("db", -100);
            const float sharpness = band["sharpness"];
            const double x = band.getProperty("x", 0.5);
            const double y = band.getProperty("y", 0.5);
            const double bend = band.getProperty("bend", 0.12);
            const double weight = band.getProperty("weight", 1.);
            if (!band.hasType("Band") || !(time >= 0 && time <= 1 && phase >= 0 && phase <= 1
                    && db >= -range && db <= range && sharpness >= 0 && sharpness <= 1
                    && x >= 0 && x <= 1 && y >= 0 && y <= 1 && bend >= 0 && bend <= 1
                    && weight >= 1 && weight <= Amaranth::ControlBend::maximumWeight)
                    || (!rail.empty() && time <= rail.back().time)
                    || (i == 0 && phase != 0) || (i == count - 1 && phase != 1)) {
                return {};
            }
            rail.push_back({ time, phase, db, sharpness, { { x, y }, bend } });
            rail.back().bend.weight = weight;
        }
        if (rail.front().time != 0 || rail.back().time != 1) {
            return {};
        }
        result.rails.push_back(std::move(rail));
    }
    if (!result.ordered(0, count - 1)) {
        return {};
    }
    const int pair = tree.getProperty("pair", -1);
    if (pair > 0 && pair < count - 2) {
        result.pair = pair;
    }
    return result;
}

}
