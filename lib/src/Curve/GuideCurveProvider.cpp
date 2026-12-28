#include "GuideCurveProvider.h"

GuideCurveProvider::ScopedAccess::ScopedAccess(GuideCurveProvider* provider) :
        provider(provider) {
    if (provider != nullptr) {
        provider->beginAccess();
    }
}

GuideCurveProvider::ScopedAccess::~ScopedAccess() {
    if (provider != nullptr) {
        provider->endAccess();
    }
}
