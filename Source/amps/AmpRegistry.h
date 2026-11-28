#pragma once
#include "AmpModel.h"

namespace amp {

// Ordered list of every available amp. Order defines the "Amp" selector
// index saved in presets, so only ever APPEND new amps.
const std::vector<AmpFactory>& ampFactories();

} // namespace amp
