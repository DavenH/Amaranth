#pragma once

#include <memory>

#include <QObject>

#include <UI/Presentation/Spectrum2DPresentation.h>

namespace CycleQt {

// GUI/control-thread publication boundary. The source prepares owning numeric
// columns/ramps; reading or navigating this publication must not prepare DSP.
class Spectrum2DSource : public QObject {
    Q_OBJECT

public:
    explicit Spectrum2DSource(QObject* parent = nullptr) : QObject(parent) {}

    virtual std::shared_ptr<const Spectrum2DPresentation::Prepared> preparedSpectrum() const = 0;
    virtual Spectrum2DPresentation::State hoverState() const { return {}; }

Q_SIGNALS:
    void spectrumChanged();
    void hoverChanged();
};

}
