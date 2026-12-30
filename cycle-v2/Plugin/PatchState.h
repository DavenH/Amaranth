#pragma once

#include "PatchControls.h"
#include "Graph/PatchDiff.h"

namespace CycleV2::State {

var capture(const String& patch, const String& title, const Assignments&, const PluginParameters&);
Assignments readAssignments(const var& state);
var describe(const var& captured);
void validate(const var& state, PluginParameters&);

}
