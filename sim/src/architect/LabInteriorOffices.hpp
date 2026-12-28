#pragma once

#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk::offices {

// Cuts the open office zones of a workplace's floors into rooms along
// corridors. The zones stay as they are, so a floor holds the same jobs.
// REQ-317
void CutOffices(LabInterior& interior);

}  // namespace mechapunk::offices
