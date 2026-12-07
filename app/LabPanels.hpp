#pragma once

// The building lab's panels of building parameters (LabPanels.cpp); each
// draws its ImGui widgets and is true when one changed a value.

#include "BuildingKit.hpp"

namespace mechapunk {

bool MassingPanel(KitParams& params);
// The interiors checkbox and, with interiors on, the demand for each type
// of home and the dorm's residents per shower and kitchen.
bool InteriorPanel(KitParams& params);
// The storey, the facade and the roof.
bool DetailPanels(KitParams& params);

}  // namespace mechapunk
