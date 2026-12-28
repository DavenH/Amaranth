#include <algorithm>
#include <array>
#include <cstring>

#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <UI/Panels/GLPanelRenderer.h>
#include <UI/Panels/Panel3D.h>
#include <UI/Presentation/ColumnSurfacePresentation.h>
#include <Util/LogRegions.h>

namespace {

namespace Surface = ColumnSurfacePresentation;

struct Fixture {
    explicit Fixture(const std::vector<int>& sizes, int stride = 4) : palette(512 * stride) {
        const std::array<float, 12> samples { -1.f, -0.1f, 0.f, 0.002f, 0.02f, 0.0625f,
                                            0.25f, 0.4f, 0.8f, 1.f, 2.f, 42.f };
        storage.resize(sizes.size());
        for (size_t i = 0; i < sizes.size(); ++i) {
            auto& values = storage[i];
            values.resize(sizes[i]);
            for (int row = 0; row < sizes[i]; ++row) {
                values[row] = samples[(row + i) % samples.size()];
            }
            columns.emplace_back(values.data(), sizes[i], float(i) / float(sizes.size() - 1), i % 2 == 0 ? 60 : 72);
        }
        for (int index = 0; index < 512; ++index) {
            palette[index * stride] = Int8u(index);
            palette[index * stride + 1] = Int8u(index * 3);
            palette[index * stride + 2] = Int8u(index * 7);
            if (stride == 4) {
                palette[index * stride + 3] = Int8u(index % 251);
            }
        }
        for (size_t i = 0; i < ramps.size(); ++i) {
            ramps[i].resize(sizes[juce::jmin(int(i), int(sizes.size()) - 1)]);
            Buffer<float>(ramps[i].data(), int(ramps[i].size())).ramp(0.125f, 0.0625f);
        }
    }

    Surface::Input input(Surface::Style style) {
        return { columns, { palette.data(), int(palette.size()) }, { 499, 400, 3, 3, 3 },
                 ZoomRect(0, 0, 1, 0.95f), style,
                 [this](int key) {
                     auto& ramp = ramps[key == 60 ? 0 : 1];
                     return Buffer<float>(ramp.data(), int(ramp.size()));
                 } };
    }

    std::vector<std::vector<float>> storage;
    std::vector<Column> columns;
    std::vector<Int8u> palette;
    std::array<std::vector<float>, 2> ramps;
};

struct OriginalStrip {
    int rows {};
    std::vector<float> vertices;
    std::vector<Int8u> colours;
};

// Frozen active Panel3D recipe, before extraction: drawSurface, drawLogSurface /
// drawLinSurface, adjustLogColumnAndScale, setColumnColourIndices, setVertices,
// doColourLookup8u. No new layout/projection/index/lookup helper is used here.
// The original unused first-column read of uninitialized previous indices is
// omitted; it produced no submitted vertices or colours.
std::vector<OriginalStrip> originalRecipe(const Surface::Input& input) {
    const int capacity = input.columns.front().size();
    ScopedAlloc<float> values(capacity);
    ScopedAlloc<float> temporary(juce::jmin(512, capacity));
    ScopedAlloc<float> x(int(input.columns.size()));
    ScopedAlloc<float> y(capacity);
    ScopedAlloc<Int16s> previous(capacity);
    ScopedAlloc<Int16s> current(capacity);
    const float slope = (input.columns.back().x - input.columns.front().x) / float(input.columns.size() - 1);
    x.ramp(0, slope).add(-input.zoom.x)
            .mul((input.bounds.width - input.bounds.paddingLeft - input.bounds.paddingRight) / input.zoom.w)
            .add(input.bounds.paddingLeft);
    int lastKey = 0;
    int lastRows = 0;
    std::vector<OriginalStrip> result;
    for (size_t index = 0; index < input.columns.size(); ++index) {
        const auto& column = input.columns[index];
        int rows = column.size();
        bool project = false;
        if (input.style.logarithmicY) {
            if ((input.style.adjustColumns || index == 0) && (column.midiKey != lastKey || index == 0)) {
                input.logRegion(column.midiKey).copyTo(y);
                project = true;
                lastKey = column.midiKey;
            }
            column.copyTo(values);
        } else {
            if (rows <= 512) {
                column.copyTo(values);
            } else {
                const int factor = rows / 512;
                rows = 512;
                auto accumulated = values.withSize(rows);
                auto sampled = temporary.withSize(rows);
                accumulated.zero();
                const int merges = input.style.reducedDetail ? 1 : factor;
                for (int phase = 0; phase < merges; ++phase) {
                    sampled.downsampleFrom(column, factor, phase);
                    accumulated.add(sampled);
                }
                if (merges > 1) {
                    accumulated.mul(1 / float(merges));
                }
            }
            if (rows != lastRows) {
                y.withSize(rows).ramp();
                project = true;
            }
            lastRows = rows;
        }
        if (project) {
            y.withSize(rows).mul(-1).add(1 - input.zoom.y)
                    .mul((input.bounds.height - 2 * input.bounds.verticalPadding) / input.zoom.h)
                    .add(input.bounds.verticalPadding);
        }
        if (index > 0) {
            current.withSize(rows).copyTo(previous.withSize(rows));
        }
        auto accumulated = values.withSize(rows);
        accumulated.mul(input.style.valueScale).add(input.style.valueOffset).clip(0, 511.f / 512.f).mul(512);
        VecOps::roundDown(accumulated, current.withSize(rows));
        current.withSize(rows).mul(input.style.colourStride);
        if (index == 0) {
            continue;
        }
        OriginalStrip strip;
        strip.rows = rows;
        strip.vertices.resize(4 * (rows + 1));
        strip.colours.resize(2 * input.style.colourStride * (rows + 1));
        float* vertex = strip.vertices.data();
        auto* colour = strip.colours.data();
        const int bytes = input.style.colourStride;
        *vertex++ = x[index - 1];
        *vertex++ = y[0] + 15;
        *vertex++ = x[index];
        *vertex++ = y[0] + 15;
        VecOps::copy(input.palette.get() + previous[0], colour, bytes);
        VecOps::copy(input.palette.get() + current[0], colour + bytes, bytes);
        colour += 2 * bytes;
        for (int row = 0; row < rows; ++row) {
            *vertex++ = x[index - 1];
            *vertex++ = y[row];
            *vertex++ = x[index];
            *vertex++ = y[row];
            VecOps::copy(input.palette.get() + previous[row], colour, bytes);
            VecOps::copy(input.palette.get() + current[row], colour + bytes, bytes);
            colour += 2 * bytes;
        }
        result.push_back(std::move(strip));
    }
    return result;
}

void requireOriginal(const Surface::Product& actual, const std::vector<OriginalStrip>& expected) {
    REQUIRE(actual.status == Surface::Status::Ready);
    REQUIRE(actual.strips.size() == expected.size());
    size_t offset = 0;
    for (size_t i = 0; i < expected.size(); ++i) {
        CAPTURE(i);
        const auto& strip = actual.strips[i];
        const auto& original = expected[i];
        REQUIRE(strip.firstVertex == offset);
        REQUIRE(strip.rows == original.rows);
        REQUIRE(2 * strip.vertexCount() == int(original.vertices.size()));
        REQUIRE(std::memcmp(actual.vertices.data() + 2 * offset, original.vertices.data(),
                original.vertices.size() * sizeof(float)) == 0);
        REQUIRE(std::memcmp(actual.colours.data() + actual.colourStride * offset, original.colours.data(),
                original.colours.size()) == 0);
        offset += strip.vertexCount();
    }
    REQUIRE(actual.vertices.size() == 2 * offset);
    REQUIRE(actual.colours.size() == actual.colourStride * offset);
}

class RecordingSurfaceRenderer final : public GLPanelRenderer {
public:
    RecordingSurfaceRenderer() : GLPanelRenderer(nullptr) {}

    void beginSurfaceGrid() override { ++begins; }
    void finishSurfaceGrid() override { ++finishes; }
    void checkErrors() override {}
    void drawSurfaceColumn(Buffer<Int8u> colours, Buffer<float> vertices, int stride, int rows) override {
        OriginalStrip strip;
        strip.rows = rows;
        strip.vertices.assign(vertices.get(), vertices.get() + vertices.size());
        strip.colours.assign(colours.get(), colours.get() + colours.size());
        strips.push_back(std::move(strip));
        colourStride = stride;
    }

    std::vector<OriginalStrip> strips;
    int begins {};
    int finishes {};
    int colourStride {};
};

class LinearSurfacePanel final : public Panel3D {
public:
    explicit LinearSurfacePanel(const std::vector<Column>& source) :
            SingletonAccessor(nullptr, "LinearSurfaceTest")
        ,   Panel3D(nullptr, "LinearSurfaceTest", nullptr, 0, false, false)
        ,   columns(source) {
        PanelHostContext context;
        context.bounds = { 0.f, 0.f, 499.f, 400.f };
        setHostContext(context);
        zoomPanel = std::make_unique<ZoomPanel>(nullptr, ZoomContext(this, nullptr, false, false));
        zoomPanel->rect.h = 0.95f;
        Image image(Image::RGB, 512, 1, true);
        for (int i = 0; i < 512; ++i) {
            image.setPixelAt(i, 0, Colour(uint8(i), uint8(i * 3), uint8(i * 7)));
        }
        gradient.read(image, true, false);
    }

    const std::vector<Column>& getColumns() const override { return columns; }
    CriticalSection& getGridLock() override { return lock; }

private:
    const std::vector<Column>& columns;
    CriticalSection lock;
};

}

TEST_CASE("Column surface preserves frozen vertex pairs bottom extension clipping and zero-anchored X",
          "[surface][column-surface][presentation][frozen-facts]") {
    Fixture fixture({ 3, 3 });
    fixture.storage[0] = { -1.f, 0.2f, 1.f };
    fixture.storage[1] = { 0.1f, 0.4f, 2.f };
    fixture.columns[0].x = 0.25f;
    fixture.columns[1].x = 0.75f;
    fixture.ramps[0] = { 0.125f, 0.5f, 0.875f };
    auto input = fixture.input({ true, false, false, 1.25f, 0.f, 4 });
    input.bounds = { 104, 106, 2, 2, 3 };
    input.zoom = {};
    Surface::Builder builder;
    Surface::Product output;
    REQUIRE(builder.build(input, output) == Surface::Status::Ready);
    const std::vector<float> vertices {
        2, 105.5f, 52, 105.5f, 2, 90.5f, 52, 90.5f, 2, 53, 52, 53, 2, 15.5f, 52, 15.5f
    };
    REQUIRE(output.vertices == vertices);
    const std::array<int, 8> indices { 0, 64, 0, 64, 128, 256, 511, 511 };
    for (size_t vertex = 0; vertex < indices.size(); ++vertex) {
        for (int byte = 0; byte < 4; ++byte) {
            REQUIRE(output.colours[4 * vertex + byte] == fixture.palette[4 * indices[vertex] + byte]);
        }
    }
}

TEST_CASE("Stepped column surfaces retain bin boundaries and nonuniform column positions",
          "[surface][column-surface][presentation]") {
    Fixture fixture({ 3, 3, 3 });
    fixture.columns[0].x = 0.25f;
    fixture.columns[1].x = 0.75f;
    fixture.columns[2].x = 1.f;
    fixture.ramps[0] = { 0.125f, 0.5f, 0.875f };
    Surface::Style style { true, false, false, 1.25f, 0.5f, 4 };
    style.steppedRows = true;
    style.uniformColumns = false;
    auto input = fixture.input(style);
    input.bounds = { 104, 106, 2, 2, 3 };
    input.zoom = {};
    Surface::Builder builder;
    Surface::Product output;
    REQUIRE(builder.build(input, output) == Surface::Status::Ready);
    REQUIRE(output.strips.size() == 2);
    REQUIRE(output.strips.front().vertexCount() == 8);
    const std::vector<float> firstStrip {
        27.f, 90.5f, 77.f, 90.5f, 27.f, 53.f, 77.f, 53.f,
        27.f, 53.f, 77.f, 53.f, 27.f, 15.5f, 77.f, 15.5f
    };
    REQUIRE(std::equal(firstStrip.begin(), firstStrip.end(), output.vertices.begin()));
    REQUIRE(output.vertices[2 * output.strips.back().firstVertex + 2] == 102.f);
    for (int bin = 0; bin < 2; ++bin) {
        const auto start = output.colours.begin() + 16 * bin;
        REQUIRE(std::equal(start, start + 8, start + 8));
    }
    REQUIRE_FALSE(std::equal(output.colours.begin(), output.colours.begin() + 8, output.colours.begin() + 16));
}

TEST_CASE("Column surfaces match the frozen original log and linear streams through keys sizes and zoom",
          "[surface][column-surface][presentation][parity]") {
    Surface::Builder builder;
    Surface::Product output;
    for (const int stride : { 3, 4 }) {
        for (const bool logarithmic : { false, true }) {
            for (const bool adjust : { false, true }) {
                for (const bool reduced : { false, true }) {
                    Fixture fixture(logarithmic ? std::vector<int> { 8, 4, 8 }
                                                : std::vector<int> { 2048, 1024, 600, 8, 512 }, stride);
                    auto input = fixture.input({ logarithmic, adjust, reduced, 1.25f, 0.f, stride });
                    const auto originalValues = fixture.storage;
                    for (const ZoomRect zoom : { ZoomRect(0, 0, 1, 0.95f), ZoomRect(0.25f, 0.1f, 0.5f, 0.4f) }) {
                        CAPTURE(stride, logarithmic, adjust, reduced, zoom.x);
                        input.zoom = zoom;
                        const auto original = originalRecipe(input);
                        REQUIRE(builder.build(input, output) == Surface::Status::Ready);
                        requireOriginal(output, original);
                        REQUIRE(fixture.storage == originalValues);
                    }
                }
            }
        }
    }
}

TEST_CASE("Column surfaces use authoritative harmonic regions without resampling or per-column reprojecting",
          "[surface][column-surface][presentation][harmonics]") {
    const auto first = LogRegions::getDefaultRegion(48);
    const auto second = LogRegions::getDefaultRegion(60);
    Fixture fixture({ first.size(), second.size(), first.size() });
    fixture.columns[0].midiKey = 48;
    fixture.columns[1].midiKey = 60;
    fixture.columns[2].midiKey = 48;
    auto input = fixture.input({ true, true, false, 1.25f, 0.f, 4 });
    input.logRegion = [](int key) { return LogRegions::getDefaultRegion(key); };
    Surface::Builder builder;
    Surface::Product output;
    REQUIRE(builder.build(input, output) == Surface::Status::Ready);
    requireOriginal(output, originalRecipe(input));
    REQUIRE(output.work.logRegionLookups == 3);
    REQUIRE(output.work.yValuesProjected == size_t(2 * first.size() + second.size()));
    REQUIRE(output.strips[0].rows == second.size());
    REQUIRE(output.strips[1].rows == first.size());
}

TEST_CASE("Column surface work is local to the borrowed column views and scratch is reused",
          "[surface][column-surface][presentation][operation-counts][ownership]") {
    Fixture fixture({ 8, 4, 8 });
    auto input = fixture.input({ true, false, false, 1.25f, 0.f, 4 });
    Surface::Builder builder;
    Surface::Product output;
    REQUIRE(builder.build(input, output) == Surface::Status::Ready);
    const auto vertices = output.vertices;
    const auto colours = output.colours;
    const auto* allocation = output.vertices.data();
    for (size_t i = 0; i < fixture.storage.size(); ++i) {
        const int rows = fixture.columns[i].size();
        fixture.storage[i].resize(1000000, 0.9f);
        fixture.columns[i] = Buffer<float>(fixture.storage[i].data(), rows);
    }
    REQUIRE(builder.build(input, output) == Surface::Status::Ready);
    REQUIRE(output.vertices.data() == allocation);
    REQUIRE(output.vertices == vertices);
    REQUIRE(output.colours == colours);
    REQUIRE(output.work.columnMetadataReads == 3);
    REQUIRE(output.work.columnsPrepared == 3);
    REQUIRE(output.work.sourceValuesCopied == 20);
    REQUIRE(output.work.colourValuesMapped == 20);
    REQUIRE(output.work.logRegionLookups == 1);
    REQUIRE(output.work.yValuesProjected == 8);
    REQUIRE(output.work.verticesWritten == 28);
    REQUIRE(output.work.paletteLookups == 28);
    REQUIRE(output.work.downsampleValuesRead == 0);
    REQUIRE(output.work.scratchAllocations == 0);
    fixture.storage[0][0] = 42.f;
    fixture.palette.assign(fixture.palette.size(), 0);
    REQUIRE(output.vertices == vertices);
    REQUIRE(output.colours == colours);
}

TEST_CASE("Linear column reduction retains original phase work and one projection per row-size run",
          "[surface][column-surface][presentation][operation-counts][linear]") {
    Fixture fixture({ 2048, 1024, 512 }, 3);
    Surface::Builder builder;
    Surface::Product output;
    for (const bool reduced : { false, true }) {
        const auto input = fixture.input({ false, false, reduced, 1.f, 0.5f, 3 });
        REQUIRE(builder.build(input, output) == Surface::Status::Ready);
        requireOriginal(output, originalRecipe(input));
        REQUIRE(output.work.columnMetadataReads == 3);
        REQUIRE(output.work.columnsPrepared == 3);
        REQUIRE(output.work.downsampleValuesRead == size_t(reduced ? 1024 : 3072));
        REQUIRE(output.work.sourceValuesCopied == 512);
        REQUIRE(output.work.colourValuesMapped == 1536);
        REQUIRE(output.work.yValuesProjected == 512);
        REQUIRE(output.work.logRegionLookups == 0);
        REQUIRE(output.work.verticesWritten == 2052);
        REQUIRE(output.work.paletteLookups == 2052);
    }
}

TEST_CASE("Column surface rejects undefined original shapes without partial or stale publication",
          "[surface][column-surface][presentation][admission]") {
    Surface::Builder builder;
    Surface::Product output;
    Fixture fixture({ 8, 4, 8 });
    auto input = fixture.input({ true, true, false, 1.25f, 0.f, 4 });
    REQUIRE(builder.build(input, output) == Surface::Status::Ready);
    input.logRegion = [](int) { return Buffer<float>(); };
    REQUIRE(builder.build(input, output) == Surface::Status::MissingLogRegion);
    REQUIRE(output.vertices.empty());
    REQUIRE(output.colours.empty());
    REQUIRE(output.strips.empty());
    fixture.columns.resize(1);
    REQUIRE(builder.build(input, output) == Surface::Status::Empty);
    Fixture growing({ 4, 8 });
    REQUIRE(builder.build(growing.input({ true, true, false, 1.25f, 0.f, 4 }), output)
            == Surface::Status::UnsupportedColumnSize);
    Fixture overflowing({ 1025, 1025 });
    REQUIRE(builder.build(overflowing.input({ false, false, false, 1.f, 0.5f, 4 }), output)
            == Surface::Status::UnsupportedColumnSize);
    Fixture valid({ 4, 4 });
    auto invalid = valid.input({ true, true, false, 1.25f, 0.f, 4 });
    invalid.zoom.w = 0;
    REQUIRE(builder.build(invalid, output) == Surface::Status::InvalidLayout);
    invalid.zoom = {};
    invalid.palette = {};
    REQUIRE(builder.build(invalid, output) == Surface::Status::InvalidPalette);
    REQUIRE(output.vertices.empty());
    REQUIRE(output.colours.empty());
}

TEST_CASE("C1 nonlog surface submits the shared original product and keeps renderer lifecycle",
          "[surface][column-surface][presentation][legacy-submission]") {
    juce::ScopedJuceInitialiser_GUI events;
    Fixture fixture({ 2048, 1024, 512 }, 3);
    auto input = fixture.input({ false, false, false, 1.f, 0.5f, 3 });
    const auto expected = originalRecipe(input);
    RecordingSurfaceRenderer renderer;
    LinearSurfacePanel panel(fixture.columns);
    panel.setPanelRenderer(&renderer);
    panel.drawSurface();
    REQUIRE(renderer.begins == 1);
    REQUIRE(renderer.finishes == 1);
    REQUIRE(renderer.colourStride == 3);
    REQUIRE(renderer.strips.size() == expected.size());
    for (size_t i = 0; i < expected.size(); ++i) {
        REQUIRE(renderer.strips[i].rows == expected[i].rows);
        REQUIRE(renderer.strips[i].vertices == expected[i].vertices);
        REQUIRE(renderer.strips[i].colours == expected[i].colours);
    }
}


TEST_CASE("Prepared rectangular columns retain exact original colours while navigation only projects",
          "[column-surface][prepared-rectangle][navigation]") {
    Fixture fixture({ 128, 128, 128 }, 3);
    auto input = fixture.input({ false, false, false, 1.f, 0.5f, 3 });
    // Original ramp intentionally uses slope and starts at zero, ignoring x0.
    fixture.columns.front().x = 0.2f;
    fixture.columns.back().x = 0.8f;
    Surface::Builder builder;
    Surface::PreparedRectangle prepared;
    REQUIRE(builder.prepareRectangle(input.columns, input.palette, input.style, prepared) == Surface::Status::Ready);
    const std::array<ZoomRect, 3> zooms { ZoomRect(), ZoomRect(0.2f, 0.1f, 0.5f, 0.7f),
                                        ZoomRect(0.f, 0.3f, 0.8f, 0.4f) };
    std::array<std::vector<OriginalStrip>, 3> originals;
    for (size_t index = 0; index < zooms.size(); ++index) {
        input.zoom = zooms[index];
        originals[index] = originalRecipe(input);
    }
    // Projection must own the prepared colours, not borrow the source/palette.
    fixture.storage.clear();
    fixture.palette.clear();
    for (size_t index = 0; index < zooms.size(); ++index) {
        Surface::Product projected;
        REQUIRE(builder.projectRectangle(prepared, input.bounds, zooms[index], projected) == Surface::Status::Ready);
        requireOriginal(projected, originals[index]);
        REQUIRE(projected.work.sourceValuesCopied == 0);
        REQUIRE(projected.work.downsampleValuesRead == 0);
        REQUIRE(projected.work.colourValuesMapped == 0);
        REQUIRE(projected.work.paletteLookups == 0);
    }
}
