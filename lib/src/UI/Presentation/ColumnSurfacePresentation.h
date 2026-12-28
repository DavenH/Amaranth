#pragma once

#include <cstddef>
#include <functional>
#include <vector>

#include "../../Array/Column.h"
#include "../../Array/ScopedAlloc.h"
#include "ViewportGeometry.h"

namespace ColumnSurfacePresentation {

inline constexpr int gradientWidth = 512;
inline constexpr int maxLinearRows = 512;

enum class Status { Ready, Empty, InvalidLayout, InvalidPalette, UnsupportedColumnSize, MissingLogRegion };

struct Style {
    bool logarithmicY {};
    bool adjustColumns {};
    bool reducedDetail {};
    float valueScale { 1.f };
    float valueOffset { 0.5f };
    int colourStride { 3 };
    bool steppedRows {};
    bool uniformColumns { true };
};

using LogRegion = std::function<Buffer<float>(int midiKey)>;

struct Input {
    const std::vector<Column>& columns;
    Buffer<Int8u> palette;
    ViewportGeometry::Bounds bounds;
    ZoomRect zoom;
    Style style;
    LogRegion logRegion;
};

struct Work {
    size_t columnMetadataReads {};
    size_t columnsPrepared {};
    size_t sourceValuesCopied {};
    size_t downsampleValuesRead {};
    size_t colourValuesMapped {};
    size_t logRegionLookups {};
    size_t yValuesProjected {};
    size_t paletteLookups {};
    size_t verticesWritten {};
    size_t scratchAllocations {};
};

struct Strip {
    size_t firstVertex {};
    int rows {}; // Number of quads, including zero-height joins for stepped bins.

    int vertexCount() const { return 2 * (rows + 1); }
};

// Owning, pointer-free publication. XY floats and straight (not premultiplied)
// RGB(A) bytes retain the original quad-strip pair order. Each strip repeats its
// first row with Y + 15 for a smooth surface, or emits one flat quad per bin.
// Nothing is clipped to the plot or resampled between harmonics.
struct Product {
    std::vector<float> vertices;
    std::vector<Int8u> colours;
    std::vector<Strip> strips;
    int colourStride {};
    Status status { Status::Empty };
    Work work;

    void clear();
};

// Uniform linear-grid values prepared once; navigation owns only projection.
// RGB(A) bytes retain the original pair order and terminal row duplication.
struct PreparedRectangle {
    std::vector<Int8u> colours;
    std::vector<Strip> strips;
    int columns {};
    int rows {};
    int colourStride {};
    float slope {};
    Status status { Status::Empty };
    Work work;
};

// Serialized control/render preparation only, never the audio thread. Input
// columns, palette and log-region views are borrowed solely during build().
// Reuses SIMD scratch; output owns all publication data. O(columns + processed
// values + emitted vertices), excluding the caller's existing region lookup.
// Finite source values are required, as in the original prepared-grid contract.
// Undefined original inputs (uninitialized row growth, invalid ramps or linear
// downsampling that would overrun its destination) are rejected, not synthesized.
class Builder {
public:
    Status build(const Input& input, Product& output);
    // No viewport reads. Nonlinear/ragged inputs retain build()'s mature path.
    Status prepareRectangle(const std::vector<Column>& columns, const Buffer<Int8u>& palette,
                            const Style& style, PreparedRectangle& output);
    // Reuses prepared colours; no source values, downsampling or palette mapping.
    Status projectRectangle(const PreparedRectangle& prepared, const ViewportGeometry::Bounds& bounds,
                            const ZoomRect& zoom, Product& output);
    void clear();

private:
    static Status sizeProduct(const std::vector<Column>& columns, const Buffer<Int8u>& palette,
                              const Style& style, Product& output, bool positions = true, bool* rectangular = nullptr);
    Status prepareRectangleValues(const std::vector<Column>& columns, const Buffer<Int8u>& palette,
                                  const Style& style, Product& layout, PreparedRectangle& output);
    Status projectRectanglePositions(const PreparedRectangle& prepared, const ViewportGeometry::Bounds& bounds,
                                     const ZoomRect& zoom, Product& output);
    void sizeScratch(int columns, int rows, Work& work);
    bool projectY(const Input& input, const Column& column, int rows, bool first, Work& work);
    void prepareValues(const Column& column, int rows, const Style& style, Work& work);
    void colourIndices(int rows, const Style& style, bool first, Work& work);
    void writePositions(const Strip& strip, int column, Buffer<float> destination, Work& work, bool stepped = false) const;
    void lookupColours(const Strip& strip, Buffer<Int8u> palette, Buffer<Int8u> destination, int stride, Work& work, bool stepped = false) const;
    bool prepareColumns(const Input& input, Product& output);

    int lastKey {};
    int lastRows {};
    ScopedAlloc<float> values;
    ScopedAlloc<float> downsampled;
    ScopedAlloc<float> scaledX;
    ScopedAlloc<float> scaledY;
    ScopedAlloc<Int16s> previousIndices;
    ScopedAlloc<Int16s> currentIndices;
};

}
