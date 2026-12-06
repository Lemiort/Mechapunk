// The shell every floor plan is built in (task R, step R3): the core at its
// place, the corridors of the arms, the outside walls along the plate's
// outline, and plant floors.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "InteriorKit.hpp"

namespace mechapunk {
namespace interior_detail {

std::pair<std::uint32_t, std::uint32_t> ArmShare(std::size_t count, std::uint32_t first,
                                                 std::uint32_t second) {
    const auto wanted = static_cast<std::uint32_t>(count);
    if (first + second == 0) {
        return {wanted, 0};
    }
    // In proportion to what each arm holds, rounded half up toward the first.
    std::uint32_t inFirst = ((wanted * first * 2) + first + second) / ((first + second) * 2);
    inFirst = std::min(inFirst, first);
    // What the second arm cannot take stays in the first.
    if (wanted - inFirst > second) {
        inFirst = wanted - second;
    }
    if (inFirst > wanted) {
        inFirst = wanted;
    }
    return {inFirst, wanted - inFirst};
}

std::vector<std::uint32_t> SplitBays(std::uint32_t bays, std::uint32_t count) {
    std::vector<std::uint32_t> parts;
    if (count == 0) {
        return parts;
    }
    for (std::uint32_t part = 0; part < count; ++part) {
        parts.push_back((bays / count) + (part < bays % count ? 1U : 0U));
    }
    return parts;
}

void Core(FloorPlan& plan, const Layout& layout) {
    const float dx = layout.Shift();
    FloorFinish(plan, {CoreWest(layout.core), layout.CoreBack()},
                {CoreEast(layout.core), layout.CoreFront()}, kCorridorFloor);
    Place(plan, PropKind::Stairs, {-10.5F + dx, 0.0F, 5.8F}, {0.0F, 1.0F});
    // One shaft across the core, or two of 1.9 m side by side; none in a
    // building too low for an elevator.
    if (plan.elevatorCars == 1) {
        plan.boxes.push_back({.minimum = {-12.4F + dx, 0.0F, -5.2F},
                              .maximum = {-8.6F + dx, kWallHeightMeters, -1.75F},
                              .color = kShaft,
                              .glass = true});
        Place(plan, PropKind::ElevatorDoors, {-10.5F + dx, 0.0F, -1.7F}, {0.0F, 1.0F});
    } else if (plan.elevatorCars >= 2) {
        plan.boxes.push_back({.minimum = {-12.4F + dx, 0.0F, -5.2F},
                              .maximum = {-10.5F + dx, kWallHeightMeters, -1.75F},
                              .color = kShaft,
                              .glass = true});
        plan.boxes.push_back({.minimum = {-10.5F + dx, 0.0F, -5.2F},
                              .maximum = {-8.6F + dx, kWallHeightMeters, -1.75F},
                              .color = kShaft,
                              .glass = true});
        Place(plan, PropKind::ElevatorDoors, {-11.45F + dx, 0.0F, -1.7F}, {0.0F, 1.0F});
        Place(plan, PropKind::ElevatorDoors, {-9.55F + dx, 0.0F, -1.7F}, {0.0F, 1.0F});
    }
    HangLamp(plan, {-10.5F + dx, 0.0F, 1.2F}, {});
    // A wall between the core and every side of an arm with rooms on it,
    // open where the corridor leaves.
    for (std::uint32_t arm = 0; arm < 2; ++arm) {
        const float x = ArmStart(layout.core, arm);
        for (const float side : {1.0F, -1.0F}) {
            if (layout.Bays(arm, side) == 0) {
                continue;
            }
            const float face = side > 0.0F ? layout.CoreFront() : -layout.CoreBack();
            Wall(plan, {x, side * kCorridorHalf}, {x, side * face}, kInteriorThickness, {},
                 kPlaster);
        }
    }
}

void Corridor(FloorPlan& plan, const Layout& layout, std::uint32_t arm, vec3 floor,
              sim::EntityId room) {
    const std::uint32_t bays = layout.ArmLength(arm);
    if (bays == 0) {
        return;
    }
    const float start = ArmStart(layout.core, arm);
    const float end = layout.BayX(arm, bays);
    FloorFinish(plan, {start, -kCorridorHalf}, {end, kCorridorHalf}, floor);
    const std::uint32_t lamps = std::max(1U, (bays + 1) / 2);
    for (std::uint32_t lamp = 0; lamp < lamps; ++lamp) {
        const float along = (static_cast<float>(lamp) + 0.5F) / static_cast<float>(lamps);
        HangLamp(plan, {start + ((end - start) * along), 0.0F, 0.0F}, room);
    }
}

void Exterior(FloorPlan& plan, const Layout& layout, const std::vector<Opening>& streetDoors) {
    for (const OutsideWall& wall : OutlineOf(layout.plate, layout.core)) {
        const bool alongX = wall.z0 == wall.z1;
        const float start = alongX ? wall.x0 : wall.z0;
        std::vector<Opening> doors;
        if (alongX && wall.outZ > 0.0F && wall.z0 >= kHalfDepth - 0.01F) {
            for (const Opening& door : streetDoors) {
                if (door.to > wall.x0 && door.from < wall.x1) {
                    doors.push_back(door);
                }
            }
        }
        std::vector<Opening> openings = doors;
        if (!layout.plate.plant) {
            for (const float middle : WindowsAlong(wall, layout.core)) {
                // Slits light the stairs; every other window is a bay's.
                const float width = wall.core ? 0.5F : kWindowWidth;
                const Opening window{.from = start + middle - (width * 0.5F),
                                     .to = start + middle + (width * 0.5F),
                                     .bottom = wall.core ? 0.5F : kSill,
                                     .top = wall.core ? 2.6F : kLintel,
                                     .glass = true};
                const bool clear = std::ranges::none_of(doors, [&](const Opening& door) {
                    return window.from < door.to + 0.3F && window.to > door.from - 0.3F;
                });
                if (clear) {
                    openings.push_back(window);
                }
            }
        }
        Wall(plan, {wall.x0, wall.z0}, {wall.x1, wall.z1}, kExteriorThickness, openings,
             kConcrete);
    }
}

void PlantFloor(FloorPlan& plan, const Layout& layout) {
    Core(plan, layout);
    for (std::uint32_t arm = 0; arm < 2; ++arm) {
        Corridor(plan, layout, arm, kCorridorFloor);
        const float direction = ArmDirection(arm);
        for (const float side : {1.0F, -1.0F}) {
            const std::uint32_t bays = layout.Bays(arm, side);
            if (bays == 0) {
                continue;
            }
            FloorFinish(plan, {ArmStart(layout.core, arm), side * kCorridorHalf},
                        {layout.BayX(arm, bays), side * kHalfDepth}, kConcrete);
            // A boiler and a rack of switchgear in every bay, against the
            // outside wall.
            for (std::uint32_t bay = 0; bay < bays; ++bay) {
                const float x = layout.BayX(arm, bay) + (direction * kBayMeters * 0.5F);
                Place(plan, bay % 2 == 0 ? PropKind::Furnace : PropKind::ServerRack,
                      {x, 0.0F, side * (kHalfDepth - 2.0F)}, {0.0F, -side});
            }
        }
    }
    Exterior(plan, layout, {});
}

}  // namespace interior_detail
}  // namespace mechapunk
