#pragma once

#include <Inter/Dimensions.h>
#include <UI/ColorGradient.h>
#include <UI/Presentation/ColumnSurfacePresentation.h>

#include "CurveViewportPresentation.h"

namespace EnvelopeSurfacePresentation {

const char* title();
Dimensions dimensions(int primary);
CurveViewportPresentation viewport();
ColumnSurfacePresentation::Style surfaceStyle();
void readPalette(ColorGradient& gradient);

}
