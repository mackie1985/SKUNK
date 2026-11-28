#pragma once
#include "AmpModel.h"

namespace amp {

// Ordered list of every available amp (menu order). The position is the
// "amp" parameter value saved in presets and sessions. The list was re-sorted
// once before release (presets saved earlier are migrated on load, see
// SkunkProcessor::applyStateXml); from now on, insert new amps where they fit
// and bump kStateLayout with a migration, or simply append.
const std::vector<AmpFactory>& ampFactories();

} // namespace amp
