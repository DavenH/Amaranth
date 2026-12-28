#pragma once

#include <memory>

#include <QObject>

#include <UI/Presentation/WaveformProcessedPresentation.h>
#include <UI/Presentation/WaveformWaterfallPresentation.h>

namespace CycleQt {

// GUI/control-thread publication of owning selected Time cross-sections.
// Navigation and material reads never consult a DSP or document owner.
class WaveformProcessedSource : public QObject {
    Q_OBJECT

public:
    explicit WaveformProcessedSource(QObject* parent = nullptr) : QObject(parent) {}

    virtual std::shared_ptr<const WaveformProcessedPresentation::Prepared> preparedWaveform() const = 0;
    virtual std::shared_ptr<const WaveformWaterfallPresentation::Prepared> preparedWaterfall() const { return {}; }
    virtual WaveformProcessedPresentation::State presentationState() const = 0;

Q_SIGNALS:
    void waveformChanged();
};

}
