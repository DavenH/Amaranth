#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Util/LogRegions.h>

#include "SpectrumInter2D.h"
#include "SpectrumPointerInteraction.h"
#include "../App/SpectrumGraphicSource.h"
#include "../Inter/SpectrumInter3D.h"
#include "../UI/Panels/Console.h"
#include "../UI/Panels/PlaybackPanel.h"
#include "../UI/VertexPanels/Spectrum3D.h"
#include "../UI/VisualDsp.h"
#include "../Util/CycleEnums.h"


SpectrumInter2D::SpectrumInter2D(SingletonRepo* repo) :
        Interactor2D(repo, "SpectrumInter2D",
                     Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue)),
        SingletonAccessor(repo, "SpectrumInter2D") {
}

void SpectrumInter2D::init() {
    Interactor::init();
    spectrum3D = &getObj(Spectrum3D);
    updateSource = UpdateSources::SourceSpectrum2D;
    layerType = LayerGroups::GroupSpect;
    closestHarmonic = -1;
    scratchesTime = true;
    setRasterizer(SpectrumGraphicSource(*repo).configure());

    float freqMargin = getRealConstant(FreqMargin);

    vertexProps.dimensionNames.set(Vertex::Phase, "Freq");
    vertexProps.dimensionNames.set(Vertex::Amp, "Magn");
    vertexProps.ampVsPhaseApplicable = true;

    vertexLimits[Vertex::Phase].setEnd(1.f + freqMargin);
    vertexLimits[Vertex::Phase].setStart(-freqMargin);
}

bool SpectrumInter2D::locateClosestElement() {
    bool changedElement = Interactor2D::locateClosestElement();

    const int oldHarmonic = closestHarmonic;
    ScopedLock sl(vertexLock);

    const vector <Column> &columns = getObj(VisualDsp).getFreqColumns();
    if (columns.empty()) {
        closestHarmonic = 0;
        return changedElement;
    }

    const int index = SpectrumGraphicSource::displayedColumnIndex(
            getObj(PlaybackPanel).getProgress(), columns.size());
    const auto ramp = getObj(LogRegions).getRegion(columns[index].midiKey);
    closestHarmonic = SpectrumPointerInteraction::closestHarmonic(
            state.currentMouse.x, ramp.size(), getRealConstant(LogFreqTensionScale));

    jassert(closestHarmonic >= 0 && closestHarmonic < ramp.size());

    if (oldHarmonic != closestHarmonic) {
        flag(SimpleRepaint) = true;
    }

    return changedElement;
}

void SpectrumInter2D::doExtraMouseUp() {
    SpectrumGraphicSource(*repo).completeSelectionRelease(*getMesh());
}

void SpectrumInter2D::showCoordinates() {
    const vector <Column> &columns = getObj(VisualDsp).getFreqColumns();

    if (columns.empty()) {
        Interactor::showCoordinates();
        return;
    }

    const int index = SpectrumGraphicSource::displayedColumnIndex(
            getObj(PlaybackPanel).getProgress(), columns.size());
    const auto& column = columns[index];
    const auto message = SpectrumPointerInteraction::coordinates(
            { { column.get(), column.size() }, columns.front().size(), column.midiKey,
              closestHarmonic, getSetting(MagnitudeDrawMode) == 1, spectrum3D->getScaleFactor(),
              float(getConstant(AmpTensionScale)) });
    if (message) {
        showConsoleMsg(*message);
    } else {
        Interactor::showCoordinates();
    }
}

bool SpectrumInter2D::isCurrentMeshActive() {
    return SpectrumGraphicSource(*repo).isCurrentActive();
}

Interactor* SpectrumInter2D::getOppositeInteractor() {
    return &getObj(SpectrumInter3D);
}
