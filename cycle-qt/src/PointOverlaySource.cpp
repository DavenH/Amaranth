#include <utility>

#include "PointOverlaySource.h"

namespace CycleQt {

void PointOverlaySource::publishAxePreview(std::shared_ptr<const PointOverlayProduct>& product,
                                         std::optional<AxeOverlayPresentation::Line> preview) {
    if ((!product && !preview) || (product && product->axePreview == preview)) {
        return;
    }
    auto next = product ? std::make_shared<PointOverlayProduct>(*product) : std::make_shared<PointOverlayProduct>();
    next->axePreview = std::move(preview);
    product = std::move(next);
    // Publication may synchronously retire the source; nothing follows the signal.
    Q_EMIT changed();
}

}
