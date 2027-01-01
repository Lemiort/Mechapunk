// The lamps of a building's open floor: a grid over each unit's rect and
// along its corridor, lit as the venue, apartment or work rules allow, from
// the re-planned floor's units (task S6, step S6e).

#include "CityView.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <unordered_set>
#include <vector>
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Venues.hpp"

#include "CityViewInternal.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {
namespace {

constexpr vec3 kWarmLamp{1.0F, 0.82F, 0.6F};

constexpr vec3 kCoolLamp{0.85F, 0.92F, 1.0F};

// The lot's half-extents the plan's raw metres are shifted by, the way
// `GenerateBuilding` centres its interior (InteriorCut.cpp's LotShift,
// re-implemented here so the module stays self-contained).
glm::vec3 LotShift(const KitParams& params) {
    return {static_cast<float>(params.lotWidth) * 0.5F, 0.0F,
            static_cast<float>(params.lotDepth) * 0.5F};
}

// Generate lamps from the re-planned floor's units and corridor (task S6,
// step S6e), in lot-centred plan metres the way `UnitRectOf` gives them: a
// lamp over each unit's rect, its room the one that stands in the unit (`RoomUnitsOf`), and
// corridor lamps with no room, always on. Nothing where the floor holds no
// plan (a workplace's machine floor).
std::vector<Lamp> GenerateInteriorLamps(const InteriorReplan& replan,
                                        const sim::Building& building,
                                        std::uint32_t floor) {
    std::vector<Lamp> lamps;
    if (floor >= replan.floorRead.size()) {
        return lamps;
    }
    const InteriorRead& read = replan.reads.at(replan.floorRead.at(floor));
    // The plan holds only floors with rooms, each naming its floor; the
    // floor may be absent (a workplace's machine floor holds none).
    const LabFloorPlan* found = nullptr;
    for (const LabFloorPlan& candidate : read.interior.floors) {
        if (candidate.floor == floor) {
            found = &candidate;
        }
    }
    if (found == nullptr) {
        return lamps;
    }
    const LabFloorPlan& planFloor = *found;
    constexpr float kLampSpacing = 6.0F;

    // Lamps over each unit's rect.
    const std::vector<RoomUnit> rooms = RoomUnitsOf(building, planFloor);
    for (std::size_t unit = 0; unit < planFloor.units.size(); ++unit) {
        const LabRect rect = UnitRectOf(replan, floor, static_cast<std::uint32_t>(unit));
        if (rect.x0 >= rect.x1 || rect.z0 >= rect.z1) {
            continue;
        }
        const float width = rect.x1 - rect.x0;
        const float depth = rect.z1 - rect.z0;
        const int columns = std::max(1, static_cast<int>(std::round(width / kLampSpacing)));
        const int rows = std::max(1, static_cast<int>(std::round(depth / kLampSpacing)));
        // A stock room is lit with the room it is part of. REQ-356
        const std::uint32_t lit = planFloor.units[unit].storeOf.value_or(static_cast<std::uint32_t>(unit));
        const auto stands = std::ranges::find(rooms, lit, &RoomUnit::unit);
        const sim::EntityId room = stands != rooms.end() ? stands->room : sim::EntityId{};
        for (int row = 0; row < rows; ++row) {
            for (int column = 0; column < columns; ++column) {
                const vec3 position{rect.x0 + width * (static_cast<float>(column) + 0.5F) / static_cast<float>(columns),
                                    2.3F - 0.05F,
                                    rect.z0 + depth * (static_cast<float>(row) + 0.5F) / static_cast<float>(rows)};
                lamps.push_back({.position = position, .room = room});
            }
        }
    }

    // Corridor lamps: no room, always on. The plan's corridor and inside are
    // in the plan's raw lot metres; the lot's half-extents come off them the
    // way `UnitRectOf` takes its rects off.
    if (planFloor.corridor && planFloor.corridorZ0 < planFloor.corridorZ1) {
        const glm::vec3 shift = LotShift(read.params);
        const float depth = planFloor.corridorZ1 - planFloor.corridorZ0;
        const float x0 = planFloor.inside.x0 - shift.x;
        const float x1 = planFloor.inside.x1 - shift.x;
        const float z0 = planFloor.corridorZ0 - shift.z;
        const int columns = std::max(1, static_cast<int>(std::round((x1 - x0) / kLampSpacing)));
        const int rows = std::max(1, static_cast<int>(std::round(depth / kLampSpacing)));
        for (int row = 0; row < rows; ++row) {
            for (int column = 0; column < columns; ++column) {
                const vec3 position{x0 + (x1 - x0) * (static_cast<float>(column) + 0.5F) / static_cast<float>(columns),
                                    2.3F - 0.05F,
                                    z0 + depth * (static_cast<float>(row) + 0.5F) / static_cast<float>(rows)};
                lamps.push_back({.position = position, .room = sim::EntityId{}});
            }
        }
    }

    return lamps;
}

}  // namespace

void CityView::SubmitInteriorLamps(const WorldFrame& frame, double renderTick,
                                   const BuildingShape& shape, std::uint32_t current,
                                   const sim::Building* building) {
    const double minute = std::fmod(renderTick, static_cast<double>(sim::kMinutesPerDay));
    const bool night = minute >= kBedtime || minute < kWakeUp;
    // Lamps re-sourced from the re-planned floor's units. A lamp is on when
    // its room holds a robot, as the venue, apartment or work rules allow.
    if (building != nullptr && interior_ && interior_->building == building->id.value &&
        current < interior_->replan.floorRead.size()) {
        // The rooms a robot stays in, the way the robot pass reads them.
        std::unordered_set<std::uint64_t> occupied;
        for (const RobotFrame& robot : frame.robots) {
            // Drivers out on the line are not in their crew room.
            if (robot.activity != sim::RobotActivity::Walking && !DriverAway(robot, renderTick)) {
                occupied.insert(robot.location.value);
            }
        }
        const std::vector<Lamp> lamps = GenerateInteriorLamps(interior_->replan, *building, current);
        for (const Lamp& lamp : lamps) {
            if (litLamps_.size() >= kLampPool) break;
            bool on = true;
            vec3 color = kWarmLamp;
            if (const auto found = rooms_.Find(lamp.room)) {
                const bool lit = occupied.contains(lamp.room.value);
                if (const sim::VenueRules* rules = sim::FindVenueRules(found->room->kind)) {
                    on = lit || sim::IsOpen(*rules, static_cast<std::uint32_t>(minute));
                } else if (found->room->kind == sim::RoomKind::Apartment) {
                    on = lit && !night;
                } else {
                    on = lit;
                    color = kCoolLamp;
                }
            }
            if (on) litLamps_.push_back({.position = ToWorld(shape, current, lamp.position), .color = color});
        }
    }
}

}  // namespace mechapunk