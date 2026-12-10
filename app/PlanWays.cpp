// The plan's stair points and lift doors (task S6, step S6d). See PlanWays.hpp.

#include "PlanWays.hpp"

#include <algorithm>

namespace mechapunk {
namespace {

// The core's own measures, as the cutaway draws them (LabInteriorWalls.cpp).
constexpr float kLanding = 1.2F;
constexpr float kShaft = 2.2F;

}  // namespace

std::vector<NavPoint> StairPoints(const Stair& stair, std::uint32_t from, std::uint32_t to) {
    std::vector<NavPoint> way;
    if (stair.flight <= 0 || from == to) {
        return way;
    }
    const auto add = [&](float x, float z, std::uint32_t level) {
        way.push_back({.position = {x, 0.0F, z}, .floor = level, .outside = false});
    };
    // The stair's two ends: its foot at x0, where a flight starts and ends
    // on a floor, and its head at the run's east end, where the half landing
    // stands; each flight's middle across its band.
    const float foot = stair.x0;
    const float head = stair.x0 + stair.run;
    const float zBand1 = stair.z1 + stair.band * 0.5F;
    const float zBand2 = stair.z2 + stair.band * 0.5F;
    const std::uint32_t top = std::max(from, to);
    const std::uint32_t bottom = std::min(from, to);
    // Down: onto the stair at each floor, down its flights to the half
    // landing east and back to the floor below - the old `Flights` order
    // (Interior.cpp), its landing, each flight and the half landing in the
    // same sequence, the half landing's points kept at the bottom floor
    // because the way down crosses it. Up is the same points the other way.
    add(foot, zBand2, top);
    for (std::uint32_t level = top; level-- > bottom;) {
        add(head, zBand2, level);
        add(head, zBand1, level);
        add(foot, zBand1, level);
        if (level > bottom) {
            add(foot, zBand2, level);
        }
    }
    if (from < to) {
        std::ranges::reverse(way);
    }
    return way;
}

std::vector<NavPoint> LiftDoors(const KitParams& params, const LabInterior& interior,
                                std::uint32_t floor) {
    std::vector<NavPoint> doors;
    const auto found = std::ranges::find(interior.floors, floor, &LabFloorPlan::floor);
    if (found == interior.floors.end() || found->core.Width() < 1.0F) {
        return doors;
    }
    const LabRect& core = found->core;
    const Stair stair = StairOf(params, interior);
    // The shafts stand at the core's east end, from its east wall in, and a
    // stair's landing and run keep the first shaft's west wall off them
    // (LabInteriorWalls.cpp `Core`).
    const float xs = core.x0 + 0.2F;
    const float run = stair.x0 + stair.run - xs;
    for (std::uint32_t lift = 0; lift < interior.lifts; ++lift) {
        const float x1 = core.x1 - 0.2F - static_cast<float>(lift) * (kShaft + 0.2F);
        const float x0 = x1 - kShaft;
        if (x0 < xs + run + kLanding + 0.2F) {
            break;
        }
        const float z0 = core.z0 + 0.1F;
        const float z1 = std::min(core.z1 - 0.6F, z0 + kShaft);
        // The door's gap stands in the shaft's wall toward the hall, and the
        // point before it 0.7 m out, as `ElevatorDoor` gave it
        // (Interior.cpp). A core in front of its corridor turns its stair
        // and lifts round (CoreAdd in LabInteriorWalls.cpp), door and all.
        const float middle = (x0 + x1) * 0.5F;
        float zDoor = z1 + 0.7F;
        if (stair.flipped) {
            zDoor = core.z0 + core.z1 - z1 - 0.7F;
        }
        doors.push_back({.position = {middle, 0.0F, zDoor}, .floor = floor, .outside = false});
    }
    return doors;
}

}  // namespace mechapunk