#pragma once

namespace CycleQt {

// Original source-completion route after local graphical preparation. Target
// follows the edited layer dependencies; EnvelopeDelegate explicitly retains
// C1 SourceEnvelope3D input/stage semantics even for a Scratch storage target.
enum class GraphicRefreshRoute { None, Target, Global, EnvelopeDelegate };

}
