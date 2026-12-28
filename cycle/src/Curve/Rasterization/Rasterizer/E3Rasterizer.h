#pragma once

#include <App/SingletonAccessor.h>
#include <App/SingletonRepo.h>
#include <App/EnvelopeSurfaceGraphicSource.h>
#include <Array/Column.h>
#include <Array/ScopedAlloc.h>
#include <Curve/Rasterization/Rasterizer/EnvelopeMorphSurfaceRasterizer.h>
#include <vector>

using std::vector;

class E3Rasterizer :
        public SingletonAccessor
    ,   public Rasterization::EnvelopeMorphSurfaceRasterizer {
public:
    explicit E3Rasterizer(SingletonRepo* repo);
    ~E3Rasterizer() override = default;
    int getIncrement();
    void init() override;
    void performUpdate(UpdateType updateType) override;
    void reset() override { cleanUp(); }

    vector<Column>& getColumns() { return grid.columns; }
    Buffer<float> getArray() { return grid.values; }

    CriticalSection& getArrayLock() { return arrayLock; }

    enum { E3LockId = 0x17b1eed5 };
private:
    EnvelopeSurfaceGraphicSource::Grid grid;

    CriticalSection arrayLock;
};
