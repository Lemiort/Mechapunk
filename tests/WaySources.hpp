#pragma once

// The shared source of the ways' tests (task S6, step S6d): how the view's
// `WaysOf` (CityRobots.cpp:41-114) sources a room's way out - over the
// building's plan read where the room saves a plan unit, the old plate way
// for the rest - and the walls of each source to check a way's legs
// against. LayoutTests.cpp, LayoutStyleTests.cpp and RouteWalksTests.cpp
// re-sourced their ways' tests onto it; the crossing predicate and
// ChestWallsOf after PlanWaysTests.cpp.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Interior.hpp"
#include "InteriorCut.hpp"
#include "PlanWays.hpp"

namespace mechapunk {

// Chest height: above window sills, below door tops (LayoutTests.cpp).
inline constexpr float kChest = 1.2F;

// Whether the segment from a to b on the floor crosses the footprint of the
// box between `minimum` and `maximum`, shrunk by a centimeter so grazing a
// door frame is fine.
inline bool Crosses(glm::vec3 a, glm::vec3 b, const glm::vec3& minimum,
                    const glm::vec3& maximum) {
    constexpr float kSlack = 0.01F;
    float enter = 0.0F;
    float exit = 1.0F;
    for (const int axis : {0, 2}) {
        const float low = minimum[axis] + kSlack;
        const float high = maximum[axis] - kSlack;
        const float delta = b[axis] - a[axis];
        if (std::abs(delta) < 1e-6F) {
            if (a[axis] <= low || a[axis] >= high) {
                return false;
            }
            continue;
        }
        float near = (low - a[axis]) / delta;
        float far = (high - a[axis]) / delta;
        if (near > far) {
            std::swap(near, far);
        }
        enter = std::max(enter, near);
        exit = std::min(exit, far);
        if (enter >= exit) {
            return false;
        }
    }
    return true;
}

inline bool Crosses(glm::vec3 a, glm::vec3 b, const WallBox& box) {
    return Crosses(a, b, box.minimum, box.maximum);
}

// The floor's wall pieces - outside walls, party walls and partitions - that
// stand at chest height above the floor's slab: a piece's y is absolute with
// the floor baked in (InteriorCut.hpp), the way `Walls` sets it
// (LabInteriorWalls.cpp).
inline std::vector<const KitPiece*> ChestWallsOf(const InteriorRead& read,
                                                 std::uint32_t floor) {
    const float slab =
        static_cast<float>(floor) * read.params.floorHeight + read.params.slabThickness;
    std::vector<const KitPiece*> walls;
    for (const KitPiece& piece : read.pieces) {
        if (piece.floor == floor &&
            (piece.kind == PieceKind::Wall || piece.kind == PieceKind::Partition) &&
            piece.minimum.y <= slab + kChest && piece.maximum.y >= slab + kChest) {
            walls.push_back(&piece);
        }
    }
    return walls;
}

// How the view's `WaysOf` sources a room's way (CityRobots.cpp:69-85): the
// building's plan read of the floor and the plan unit the room stands in,
// when the room saves one - the way runs over the plan, the old plate way
// for the rest.
struct WaySource {
    const InteriorRead* read{nullptr};
    const LabFloorPlan* labFloor{nullptr};
    const LabUnit* unit{nullptr};
};

inline WaySource SourceOf(const InteriorReplan& replan, std::uint32_t floor,
                          const sim::Room* room) {
    WaySource source;
    if (room == nullptr || floor >= replan.floorRead.size()) {
        return source;
    }
    source.read = &replan.reads.at(replan.floorRead.at(floor));
    for (const LabFloorPlan& candidate : source.read->interior.floors) {
        if (candidate.floor == floor) {
            source.labFloor = &candidate;
        }
    }
    if (source.labFloor != nullptr && HasPlanUnit(room->kind) &&
        room->unit < source.labFloor->units.size()) {
        source.unit = &source.labFloor->units.at(room->unit);
    }
    return source;
}

// The way out of `room`'s spot `spot` - a spot past the last, its door - as
// the view draws it: over the plan when the room saves a plan unit (its
// spots the patched plan's, the view's `PlanOf`), the old plate way for the
// rest. `simRoom` the sim room the plan room is, for its kind and unit;
// null, the plate way.
inline std::vector<NavPoint> WayOf(const sim::Room* simRoom,
                                   const InteriorReplan& replan, std::uint32_t floor,
                                   const RoomPlan& room, std::size_t spot,
                                   CorePlace core) {
    const WaySource source = SourceOf(replan, floor, simRoom);
    if (source.unit == nullptr) {
        return WayOut(room, spot, floor, core);
    }
    return spot < room.spots.size()
               ? WayOut(source.read->params, source.read->interior, floor, *source.unit,
                        room.spots.at(spot).position)
               : WayOut(source.read->params, source.read->interior, floor, *source.unit,
                        std::nullopt);
}

}  // namespace mechapunk
