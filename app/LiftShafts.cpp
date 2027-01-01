// REQ-349
#include "LiftShafts.hpp"

#include <algorithm>

#include "mechapunk/sim/Elevators.hpp"

namespace mechapunk {
namespace {

constexpr float kLanding = 1.2F;
constexpr float kShaft = 2.2F;
// The narrowest a robot still fits in, between walls of 15 cm.
constexpr float kNarrowest = 1.3F;
constexpr float kDoorHalf = 0.55F;
// The hall two shafts that face each other leave between them.
constexpr float kBetween = 2.0F;

}  // namespace

std::vector<LiftShaft> LiftShaftsOf(const KitParams& params, const LabInterior& interior, const LabRect& core) {
    std::vector<LiftShaft> shafts;
    if (core.Width() < 1.0F) {
        return shafts;
    }
    const Stair stair = StairOf(params, interior);
    const float stairEnd = stair.x0 + stair.run + kLanding;
    // A small core keeps no slack beside its one shaft.
    const bool tight = core.x1 - 0.2F - kShaft < stairEnd + 0.2F;
    const float slack = tight ? 0.05F : 0.2F;
    const float landing = stairEnd + slack;
    const float sum = core.z0 + core.z1;
    const auto turned = [&](LiftShaft shaft) {
        shaft.rect = {shaft.rect.x0, shaft.rect.x1, sum - shaft.rect.z1, sum - shaft.rect.z0};
        shaft.toward = -shaft.toward;
        return shaft;
    };
    for (std::uint32_t lift = 0; lift < interior.lifts; ++lift) {
        const float x1 = core.x1 - slack - (static_cast<float>(lift) * (kShaft + 0.2F));
        const float x0 = std::max(x1 - kShaft, landing);
        if (x1 - x0 < kNarrowest) {
            break;
        }
        const float z0 = core.z0 + 0.1F;
        const LiftShaft shaft{.rect = {x0, x1, z0, std::min(core.z1 - 0.6F, z0 + kShaft)},
                              .gap = std::min(kDoorHalf, ((x1 - x0) * 0.5F) - 0.2F)};
        // A core in front of its corridor turns its stair and lifts round.
        shafts.push_back(stair.flipped ? turned(shaft) : shaft);
    }
    const auto floors = static_cast<std::uint32_t>(interior.floors.size());
    if (shafts.size() == 1 && sim::CarsOf(floors, sim::ElevatorRules{}) > 1 &&
        core.z1 - core.z0 >= (2.0F * (shafts[0].rect.z1 - shafts[0].rect.z0 + 0.1F)) + kBetween &&
        shafts[0].rect.x0 > ((core.x0 + core.x1) * 0.5F) + 0.5F) {
        LiftShaft across = turned(shafts[0]);
        across.free = true;
        shafts.push_back(across);
    }
    return shafts;
}

std::vector<LiftShaft> LiftShaftsOf(const KitParams& params, const LabInterior& interior, std::uint32_t floor) {
    const auto found = std::ranges::find(interior.floors, floor, &LabFloorPlan::floor);
    return found == interior.floors.end() ? std::vector<LiftShaft>{} : LiftShaftsOf(params, interior, found->core);
}

}  // namespace mechapunk
