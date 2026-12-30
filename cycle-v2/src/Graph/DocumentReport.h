#pragma once

#include "Graph/DocumentHistory.h"

namespace CycleV2::State {

var documentPosition(const DocumentHistory&);
var documentReport(const DocumentHistory&, const String& method, const var& request);

}
