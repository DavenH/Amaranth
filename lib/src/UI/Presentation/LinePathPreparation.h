#pragma once

#include <functional>
#include <optional>

#include "../../Array/BufferXY.h"
#include "../../Curve/Mesh/VertCube.h"
#include "../../Obj/MorphPosition.h"

namespace LinePathPreparation {

inline constexpr int resolution = 256;
using GuideTables = std::function<Buffer<float>(int)>;

struct Context {
    int xDimension { Vertex::Phase };
    int yDimension { Vertex::Amp };
    bool guideApplicable { true };
    bool speedApplicable { true };
    MorphPosition morph;
};

struct Line {
    Vertex2 first;
    Vertex2 last;
    const VertCube* cube {};
    int dimension {};
    bool haveSpeed {};
};

struct Resources {
    GuideTables guide;
    Buffer<float> scratchPanel;
};

// Transient selection facts borrow the admitted cube only through prepareInto.
// The plan exposes the original conditional Scratch borrowing/locking fact.
class Plan {
public:
    bool needsScratch() const { return adjustSpeed; }

private:
    friend std::optional<Plan> select(const Context&, const Line&, const GuideTables&);
    friend bool prepareInto(BufferXY, Buffer<float>, const Plan&, const Resources&);

    Plan() = default;

    Context context;
    Line line;
    int phaseDimension {};
    int phaseChannel { -1 };
    int amplitudeChannel { -1 };
    bool adjustSpeed {};
    bool adjustPhase {};
    bool adjustAmplitude {};
};

int phaseGuideDimension(int pointDimension);
int phaseGuideChannel(const VertCube& cube, int pointDimension);
std::optional<Plan> select(const Context& context, const Line& line, const GuideTables& guide);
// Output and ramp have resolution samples. Resource views remain borrowed only
// for this call; all produced world coordinates belong to the supplied buffers.
bool prepareInto(BufferXY output, Buffer<float> ramp, const Plan& plan, const Resources& resources);

}
