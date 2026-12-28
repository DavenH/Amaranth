#include <App/CycleLayerGroups.h>
#include <UI/Presentation/WaveshaperPresentation.h>

#include "WaveshaperPointEditorModel.h"
#include "WaveshaperCurveModel.h"
#include "domain/WaveshaperPointEditor.h"

namespace CycleQt {

WaveshaperPointEditorModel::WaveshaperPointEditorModel(PresetSession& session, WaveshaperCurveModel& curve,
        QObject* parent) :
        FlatPointEditorModel(session, session.waveshaperPoints(), LayerGroups::GroupWaveshaper, curve, *curve.source(),
                [padding = session.waveshaperPoints().pointerPadding()](const PointPointerFeedback& pointer) {
                    return WaveshaperPresentation::pointerCoordinates(pointer.world.x, pointer.world.y, padding);
                },
                [&editor = session.waveshaperPoints()] {
                    editor.refresh();
                    return true;
                }, parent) {
    setObjectName(QStringLiteral("waveshaperPointEditorModel"));
    connect(curve.source(), &NumericCurveSource::changed, this, &WaveshaperPointEditorModel::refresh);
    refresh();
}

}
