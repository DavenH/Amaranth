#pragma once

namespace CycleV2 {

struct EnvelopeVertexPosition {
    int index { -1 };
    int count {};
};

struct CurvePreviewVertex {
    float x {};
    float y {};
    float curve {};
};

struct CurvePanelGridLine {
    float domainX {};
    float panelX {};
};

}
