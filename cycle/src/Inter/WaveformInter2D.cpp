#include <Algo/AutoModeller.h>
#include <App/SingletonRepo.h>
#include <App/Settings.h>

#include "WaveformInter2D.h"
#include "TimePointerInteraction.h"
#include "../App/TimeGraphicSource.h"
#include "../Audio/SynthAudioSource.h"
#include "../Inter/WaveformInter3D.h"
#include "../UI/VisualDsp.h"
#include "../UI/Panels/PlaybackPanel.h"
#include "../UI/VertexPanels/Spectrum3D.h"
#include "../UI/VertexPanels/Waveform3D.h"
#include "../Util/CycleEnums.h"

WaveformInter2D::WaveformInter2D(SingletonRepo* repo) :
        Interactor2D(repo, "WaveformInter2D",
                     Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue)),
        SingletonAccessor(repo, "WaveformInter2D") {
    updateSource = UpdateSources::SourceWaveform2D;
    layerType = LayerGroups::GroupTime;
    scratchesTime = true;

    vertsAreWaveApplicable = true;
    vertexLimits[Vertex::Phase].setEnd(TimeGraphicSource::authoringPhaseMaximum);

    vertexProps = VertexPropertySpec::componentMesh();
}

void WaveformInter2D::init() {
    Interactor::init();
    setRasterizer(TimeGraphicSource(*repo).configure());
}

void WaveformInter2D::showCoordinates() {
    const vector <Column> &timeColumns = getObj(VisualDsp).getTimeColumns();
    const int index = TimePointerInteraction::coordinateColumnIndex(
            getObj(PlaybackPanel).getX(), timeColumns.size());
    if (index < 0) {
        Interactor::showCoordinates();
        return;
    }
    const auto& column = timeColumns[index];
    showConsoleMsg(TimePointerInteraction::coordinates(
            { column.get(), column.size() }, state.currentMouse.x));
}

bool WaveformInter2D::isCurrentMeshActive() {
    return getObj(WaveformInter3D).isCurrentMeshActive();
}

Interactor* WaveformInter2D::getOppositeInteractor() {
    return &getObj(WaveformInter3D);
}

void WaveformInter2D::modelAudioCycle() {
    if (!getSetting(WaveLoaded)) {
        showConsoleMsg("Load a wave file first!");
        return;
    }

    ScopedAlloc <Float32> columnCopy;

    {
        const vector <Column> &timeColumns = getObj(VisualDsp).getTimeColumns();
        float progress = getObj(PlaybackPanel).getProgress();
        const Column &column = timeColumns[progress * ((int) timeColumns.size() - 1)];
        CriticalSection &lock = getObj(Spectrum3D).getGridLock();

        ScopedLock sl(lock);

        columnCopy.ensureSize(column.size());
        column.copyTo(columnCopy);
    }

    {
        ScopedLock sl(getObj(SynthAudioSource).getLock());

        AutoModeller modeller;
        modeller.modelToInteractor(columnCopy, this, true, 0, 0.3f);
    }

    postUpdateMessage();
}
