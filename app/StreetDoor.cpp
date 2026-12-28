// See StreetDoor.hpp.

#include "StreetDoor.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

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
    // Both lots are centred on the same spot.
    const float half = static_cast<float>(params.lotWidth) * 0.5F;
    if (const std::optional<float> door = StreetDoorOf(ground.params, ground.interior)) {
        params.doorX = *door + half - (static_cast<float>(ground.params.lotWidth) * 0.5F);
    }
    // A door wherever a way out of the ground floor ends.
    const auto open = [&](const std::vector<NavPoint>& way) {
        if (way.empty()) {
            return;
        }
        const float x = way.back().position.x + half;
        if (std::ranges::none_of(params.streetDoors, [x](float other) { return std::abs(other - x) < 0.02F; })) {
            params.streetDoors.push_back(x);
        }
    };
    open(WayFromCore(ground.params, ground.interior, 0));
    if (const LabFloorPlan* plan = FloorPlanOf(replan, 0)) {
        for (const LabUnit& unit : plan->units) {
            open(WayOut(ground.params, ground.interior, 0, unit, std::nullopt));
        }
    }
    return params;
}

}  // namespace mechapunk
