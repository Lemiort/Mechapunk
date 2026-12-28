// REQ-304
// City Hall's own rooms. Its floors are planned as any workplace's
// (LabInteriorWork.cpp): the public hall below, offices above.

#include "LabInteriorCivic.hpp"

#include "mechapunk/sim/architect/KitPlan.hpp"

namespace mechapunk {

void SeatTheCouncil(LabInterior& interior) {
    LabUnit* chamber = nullptr;
    const auto area = [](const LabUnit& unit) { return unit.rect.Width() * unit.rect.Depth(); };
    for (LabFloorPlan& plan : interior.floors) {
        if (plan.floor + 1 != kCityHallBlockFloors) {
            continue;
        }
        for (LabUnit& unit : plan.units) {
            if (unit.kind == LabSpace::Office && (chamber == nullptr || area(unit) > area(*chamber))) {
                chamber = &unit;
            }
        }
    }
    if (chamber != nullptr) {
        chamber->kind = LabSpace::CouncilChamber;
    }
}

}  // namespace mechapunk
