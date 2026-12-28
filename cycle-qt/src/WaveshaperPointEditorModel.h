#pragma once

#include "FlatPointEditorModel.h"

namespace CycleQt {

class WaveshaperCurveModel;

// Wave supplies its source notification route and literal coordinate format.
class WaveshaperPointEditorModel final : public FlatPointEditorModel {
    Q_OBJECT

public:
    WaveshaperPointEditorModel(PresetSession& session, WaveshaperCurveModel& curve, QObject* parent = nullptr);
};

}
