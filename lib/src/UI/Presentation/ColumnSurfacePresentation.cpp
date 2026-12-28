#include <limits>
#include <utility>

#include "ColumnSurfacePresentation.h"

namespace ColumnSurfacePresentation {
namespace {

int processedRows(const Column& column, const Style& style) {
    return style.logarithmicY ? column.size() : juce::jmin(maxLinearRows, column.size());
}

int stripQuads(int rows, const Style& style) {
    return style.steppedRows ? 2 * (rows - 1) - 1 : rows;
}

bool supportedRows(const Column& column, const Style& style, int firstRows) {
    const int rows = processedRows(column, style);
    if (rows < (style.logarithmicY && !style.steppedRows ? 1 : 2) || rows > firstRows) {
        return false;
    }
    const int factor = column.size() / maxLinearRows;
    return style.logarithmicY || factor <= 1 || column.size() == factor * maxLinearRows;
}

Status reject(Product& output, Status status) {
    output.vertices.clear();
    output.colours.clear();
    output.strips.clear();
    output.status = status;
    return status;
}

}

void Product::clear() {
    vertices.clear();
    colours.clear();
    strips.clear();
    colourStride = 0;
    status = Status::Empty;
    work = {};
}

Status Builder::sizeProduct(const std::vector<Column>& columns, const Buffer<Int8u>& palette,
                            const Style& style, Product& output, bool positions, bool* rectangular) {
    if ((style.colourStride != 3 && style.colourStride != 4)
            || palette.size() < gradientWidth * style.colourStride) {
        return Status::InvalidPalette;
    }
    const int firstRows = processedRows(columns.front(), style);
    if (rectangular != nullptr) {
        *rectangular = !style.logarithmicY && !style.steppedRows && style.uniformColumns;
    }
    size_t vertexCount = 0;
    for (size_t index = 0; index < columns.size(); ++index) {
        ++output.work.columnMetadataReads;
        const auto& column = columns[index];
        if (rectangular != nullptr && column.size() != columns.front().size()) {
            *rectangular = false;
        }
        if (!supportedRows(column, style, firstRows)) {
            return Status::UnsupportedColumnSize;
        }
        if (index > 0) {
            vertexCount += 2 * (size_t(stripQuads(processedRows(column, style), style)) + 1);
        }
    }
    if (vertexCount > size_t(std::numeric_limits<int>::max()) / 4) {
        return Status::UnsupportedColumnSize;
    }
    if (positions) {
        output.vertices.resize(2 * vertexCount);
    }
    output.colours.resize(style.colourStride * vertexCount);
    output.strips.resize(columns.size() - 1);
    output.colourStride = style.colourStride;
    return Status::Ready;
}

void Builder::sizeScratch(int columns, int rows, Work& work) {
    work.scratchAllocations += values.ensureSize(rows);
    work.scratchAllocations += downsampled.ensureSize(juce::jmin(maxLinearRows, rows));
    work.scratchAllocations += scaledX.ensureSize(columns);
    work.scratchAllocations += scaledY.ensureSize(rows);
    work.scratchAllocations += previousIndices.ensureSize(rows);
    work.scratchAllocations += currentIndices.ensureSize(rows);
}

bool Builder::projectY(const Input& input, const Column& column, int rows, bool first, Work& work) {
    if (!input.style.logarithmicY) {
        if (rows != lastRows) {
            auto y = scaledY.withSize(rows);
            ViewportGeometry::scaleY(y.ramp(), input.bounds, input.zoom);
            work.yValuesProjected += rows;
        }
        lastRows = rows;
        return true;
    }
    if ((input.style.adjustColumns || first) && (column.midiKey != lastKey || first)) {
        if (!input.logRegion) {
            return false;
        }
        ++work.logRegionLookups;
        const auto ramp = input.logRegion(column.midiKey);
        if (ramp.size() < rows || ramp.size() > input.columns.front().size()) {
            return false;
        }
        ramp.copyTo(scaledY);
        ViewportGeometry::scaleY(scaledY.withSize(rows), input.bounds, input.zoom);
        work.yValuesProjected += rows;
        lastKey = column.midiKey;
    }
    return true;
}

void Builder::prepareValues(const Column& column, int rows, const Style& style, Work& work) {
    auto destination = values.withSize(rows);
    if (style.logarithmicY || column.size() <= maxLinearRows) {
        column.copyTo(destination);
        work.sourceValuesCopied += rows;
        return;
    }
    const int factor = column.size() / maxLinearRows;
    const int mergeCount = style.reducedDetail ? 1 : factor;
    auto temporary = downsampled.withSize(rows);
    destination.zero();
    for (int phase = 0; phase < mergeCount; ++phase) {
        temporary.downsampleFrom(column, factor, phase);
        destination.add(temporary);
        work.downsampleValuesRead += rows;
    }
    if (mergeCount > 1) {
        destination.mul(1 / float(mergeCount));
    }
}

void Builder::colourIndices(int rows, const Style& style, bool first, Work& work) {
    if (!first) {
        currentIndices.withSize(rows).copyTo(previousIndices.withSize(rows));
    }
    auto accumulated = values.withSize(rows);
    accumulated.mul(style.valueScale)
            .add(style.valueOffset)
            .clip(0, (gradientWidth - 1) / float(gradientWidth))
            .mul(gradientWidth);
    VecOps::roundDown(accumulated, currentIndices.withSize(rows));
    currentIndices.withSize(rows).mul(style.colourStride);
    work.colourValuesMapped += rows;
}

void Builder::writePositions(const Strip& strip, int column, Buffer<float> destination,
                             Work& work, bool stepped) const {
    auto* vertex = destination.get();
    const float x0 = scaledX[column - 1];
    const float x1 = scaledX[column];
    const auto appendRow = [&](float y) {
        *vertex++ = x0;
        *vertex++ = y;
        *vertex++ = x1;
        *vertex++ = y;
    };
    if (stepped) {
        const int bins = (strip.rows + 1) / 2;
        for (int bin = 0; bin < bins; ++bin) {
            appendRow(scaledY[bin]);
            appendRow(scaledY[bin + 1]);
        }
    } else {
        appendRow(scaledY[0] + 15);
        for (int row = 0; row < strip.rows; ++row) {
            appendRow(scaledY[row]);
        }
    }
    work.verticesWritten += strip.vertexCount();
}

void Builder::lookupColours(const Strip& strip, Buffer<Int8u> palette, Buffer<Int8u> destination,
                           int stride, Work& work, bool stepped) const {
    auto* colour = destination.get();
    const auto appendRow = [&](int row) {
        VecOps::copy(palette.get() + previousIndices[row], colour, stride);
        VecOps::copy(palette.get() + currentIndices[row], colour + stride, stride);
        colour += 2 * stride;
    };
    for (int row = 0; row <= strip.rows; ++row) {
        appendRow(stepped ? row / 2 : juce::jmax(0, row - 1));
    }
    work.paletteLookups += strip.vertexCount();
}

bool Builder::prepareColumns(const Input& input, Product& output) {
    lastKey = 0;
    lastRows = 0;
    size_t firstVertex = 0;
    for (size_t index = 0; index < input.columns.size(); ++index) {
        const auto& column = input.columns[index];
        const int rows = processedRows(column, input.style);
        ++output.work.columnsPrepared;
        if (!projectY(input, column, rows, index == 0, output.work)) {
            return false;
        }
        prepareValues(column, rows, input.style, output.work);
        colourIndices(rows, input.style, index == 0, output.work);
        if (index > 0) {
            auto& strip = output.strips[index - 1];
            strip = { firstVertex, stripQuads(rows, input.style) };
            Buffer<float> vertices(output.vertices.data() + 2 * firstVertex, 2 * strip.vertexCount());
            Buffer<Int8u> colours(output.colours.data() + input.style.colourStride * firstVertex,
                    input.style.colourStride * strip.vertexCount());
            writePositions(strip, int(index), vertices, output.work, input.style.steppedRows);
            lookupColours(strip, input.palette, colours, input.style.colourStride, output.work, input.style.steppedRows);
            firstVertex += strip.vertexCount();
        }
    }
    return true;
}

Status Builder::prepareRectangle(const std::vector<Column>& columns, const Buffer<Int8u>& palette,
                                 const Style& style, PreparedRectangle& output) {
    output = {};
    if (columns.size() < 2) {
        return output.status;
    }
    Product layout;
    bool rectangular = false;
    const auto status = sizeProduct(columns, palette, style, layout, false, &rectangular);
    if (status != Status::Ready || !rectangular) {
        output.work = layout.work;
        output.status = status == Status::Ready ? Status::UnsupportedColumnSize : status;
        return output.status;
    }
    return prepareRectangleValues(columns, palette, style, layout, output);
}

Status Builder::prepareRectangleValues(const std::vector<Column>& columns, const Buffer<Int8u>& palette,
        const Style& style, Product& layout, PreparedRectangle& output) {
    output = {};
    output.work = layout.work;
    sizeScratch(int(columns.size()), columns.front().size(), output.work);
    const int rows = processedRows(columns.front(), style);
    size_t firstVertex = 0;
    for (size_t index = 0; index < columns.size(); ++index) {
        ++output.work.columnsPrepared;
        prepareValues(columns[index], rows, style, output.work);
        colourIndices(rows, style, index == 0, output.work);
        if (index > 0) {
            auto& strip = layout.strips[index - 1];
            strip = { firstVertex, rows };
            Buffer<Int8u> colours(layout.colours.data() + style.colourStride * firstVertex,
                                  style.colourStride * strip.vertexCount());
            lookupColours(strip, palette, colours, style.colourStride, output.work);
            firstVertex += strip.vertexCount();
        }
    }
    output.columns = int(columns.size());
    output.rows = rows;
    output.slope = (columns.back().x - columns.front().x) / float(columns.size() - 1);
    output.colourStride = style.colourStride;
    output.colours = std::move(layout.colours);
    output.strips = std::move(layout.strips);
    output.status = Status::Ready;
    return output.status;
}

Status Builder::projectRectangle(const PreparedRectangle& prepared, const ViewportGeometry::Bounds& bounds,
                                 const ZoomRect& zoom, Product& output) {
    output.clear();
    output.colourStride = prepared.colourStride;
    output.colours = prepared.colours;
    output.strips = prepared.strips;
    return projectRectanglePositions(prepared, bounds, zoom, output);
}

Status Builder::projectRectanglePositions(const PreparedRectangle& prepared, const ViewportGeometry::Bounds& bounds,
                                          const ZoomRect& zoom, Product& output) {
    if (prepared.status != Status::Ready) {
        output.status = prepared.status;
        return output.status;
    }
    if (bounds.width <= 0 || bounds.height <= 0 || zoom.w <= 0 || zoom.h <= 0
            || !ViewportGeometry::isValidZoom(zoom)) {
        return reject(output, Status::InvalidLayout);
    }
    const auto& last = output.strips.back();
    output.vertices.resize(2 * (last.firstVertex + last.vertexCount()));
    output.work.scratchAllocations += scaledX.ensureSize(prepared.columns);
    output.work.scratchAllocations += scaledY.ensureSize(prepared.rows);
    auto x = scaledX.withSize(prepared.columns);
    ViewportGeometry::scaleX(x.ramp(0, prepared.slope), bounds, zoom);
    auto y = scaledY.withSize(prepared.rows);
    ViewportGeometry::scaleY(y.ramp(), bounds, zoom);
    output.work.yValuesProjected += prepared.rows;
    for (size_t index = 0; index < output.strips.size(); ++index) {
        const auto& strip = output.strips[index];
        Buffer<float> vertices(output.vertices.data() + 2 * strip.firstVertex, 2 * strip.vertexCount());
        writePositions(strip, int(index + 1), vertices, output.work);
    }
    output.status = Status::Ready;
    return output.status;
}

Status Builder::build(const Input& input, Product& output) {
    output.clear();
    if (input.columns.size() < 2) {
        return output.status;
    }
    if (input.bounds.width <= 0 || input.bounds.height <= 0 || input.zoom.w <= 0 || input.zoom.h <= 0
            || !ViewportGeometry::isValidZoom(input.zoom)) {
        return reject(output, Status::InvalidLayout);
    }
    bool rectangular = false;
    const auto status = sizeProduct(input.columns, input.palette, input.style, output, true, &rectangular);
    if (status != Status::Ready) {
        return reject(output, status);
    }
    if (rectangular) {
        PreparedRectangle rectangle;
        prepareRectangleValues(input.columns, input.palette, input.style, output, rectangle);
        // C1 need not retain the prepared value between frames. Return its
        // vector ownership before projection, preserving reusable allocations.
        output.colours = std::move(rectangle.colours);
        output.strips = std::move(rectangle.strips);
        output.work = {};
        const auto projected = projectRectanglePositions(rectangle, input.bounds, input.zoom, output);
        output.work.columnMetadataReads += rectangle.work.columnMetadataReads;
        output.work.columnsPrepared += rectangle.work.columnsPrepared;
        output.work.sourceValuesCopied += rectangle.work.sourceValuesCopied;
        output.work.downsampleValuesRead += rectangle.work.downsampleValuesRead;
        output.work.colourValuesMapped += rectangle.work.colourValuesMapped;
        output.work.paletteLookups += rectangle.work.paletteLookups;
        output.work.scratchAllocations += rectangle.work.scratchAllocations;
        return projected;
    }
    sizeScratch(int(input.columns.size()), input.columns.front().size(), output.work);
    const float slope = (input.columns.back().x - input.columns.front().x) / float(input.columns.size() - 1);
    auto x = scaledX.withSize(int(input.columns.size()));
    if (input.style.uniformColumns) {
        x.ramp(0, slope);
    } else {
        for (int index = 0; index < x.size(); ++index) {
            x[index] = input.columns[(size_t) index].x;
        }
    }
    ViewportGeometry::scaleX(x, input.bounds, input.zoom);
    if (!prepareColumns(input, output)) {
        return reject(output, Status::MissingLogRegion);
    }
    output.status = Status::Ready;
    return output.status;
}

void Builder::clear() {
    values.clear();
    downsampled.clear();
    scaledX.clear();
    scaledY.clear();
    previousIndices.clear();
    currentIndices.clear();
}

}
