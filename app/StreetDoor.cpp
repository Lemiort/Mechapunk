// See StreetDoor.hpp.

#include "StreetDoor.hpp"

#include <optional>

#include "InteriorCut.hpp"
#include "PlanWays.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

namespace mechapunk {

// REQ-113
KitParams DrawnParamsOf(const sim::Building& building) {
    KitParams params = PlanParamsOf(building);
    // The plans alone: the outside needs no furniture.
    const InteriorReplan replan = ReplanInterior(building, {}, false);
    if (replan.floorRead.empty()) {
        return params;
    }
    const InteriorRead& ground = replan.reads.at(replan.floorRead.front());
    if (const std::optional<float> door = StreetDoorOf(ground.params, ground.interior)) {
        // Both lots are centred on the same spot.
        params.doorX = *door + (static_cast<float>(params.lotWidth - ground.params.lotWidth) * 0.5F);
    }
    return params;
}

}  // namespace mechapunk
