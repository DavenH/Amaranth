#pragma once

#include <memory>
#include <vector>

#include <App/MeshLibrary.h>
#include <Array/Column.h>
#include <Array/ScopedAlloc.h>
#include <Curve/Rasterization/Rasterizer/EnvelopeMorphSurfaceRasterizer.h>

class SingletonRepo;
class VisualDsp;

// One original E3 grid recipe, independent of toolkit visibility and scheduling.
class EnvelopeSurfaceGraphicSource final {
public:
    struct Grid {
        ScopedAlloc<float> values;
        std::vector<Column> columns;
    };

    struct Columns {
        struct Record {
            int offset {};
            int count {};
            float x {};
            int midiKey {};
            int latency {};
            float averagePower {};
        };

        std::vector<float> samples;
        std::vector<Record> records;
        MeshLibrary::LayerTarget target;
        MorphPosition baseMorph;
        // The renderer may advance its aliased base morph while sweeping columns.
        MorphPosition inputMorph;
        int primary {};
        int width {};
        bool detailReduced {};
    };

    explicit EnvelopeSurfaceGraphicSource(SingletonRepo& repo);
    // O(1) owning read of this source's actual rasterizer, without preparation.
    // Borrowed topology links are consumed only by checked edit input, never paint.
    Rasterization::SnapshotView preparedSnapshot() const;
    // C1 and native hosts supply their original literal display facts. Callers
    // serialize source/grid access; the recipe owns no frontend or callbacks.
    static int increment(bool detailReduced);
    static void prepareGrid(VisualDsp& visual, Rasterization::EnvelopeMorphSurfaceRasterizer& rasterizer,
                            Grid& grid, Mesh* mesh, int width, int resolution, bool detailReduced,
                            int primary, const MorphPosition& morph);
    std::shared_ptr<const Columns> prepare(int width, int primary, MorphPosition morph,
                                           bool detailReduced = false);

private:
    SingletonRepo& repo;
    Rasterization::EnvelopeMorphSurfaceRasterizer rasterizer;
    Grid grid;
};
