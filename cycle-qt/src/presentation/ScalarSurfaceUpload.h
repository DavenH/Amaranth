#pragma once

#include <memory>

#include <QImage>

#include <UI/Presentation/ScalarSurfacePresentation.h>

namespace CycleQt::ScalarSurfaceUpload {

// QRhi retains shared QImage copies until its upload commands consume them.
// The cleanup owner retains the unchanged four-float payload independently of
// the source, texture and local preparation scope. No image conversion is used.
QImage retainHeights(std::shared_ptr<const ScalarSurfacePresentation::Prepared> prepared);

}
