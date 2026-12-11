#pragma once

// The shared source of the ways' tests (task S6, steps S6d and S6f): the
// ways the view walks out of a room (`WayOutOf`, FloorRooms.hpp, the very
// function `WaysOf` calls), the walls of a floor to check a way's legs
// against, and a building of every style filled the way the simulation
// fills one. LayoutTests.cpp, FloorRoomsTests.cpp, PlanWaysTests.cpp and
// RouteWalksTests.cpp source their ways from here.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "FloorRooms.hpp"
#include "Interior.hpp"
#include "InteriorCut.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace mechapunk {

// Chest height: above window sills, below door tops.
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

// Where a room's way runs: the building's read of the floor and the plan
// unit the room stands in (`RoomPlan::unit`), null where none is left.
struct WaySource {
    const InteriorRead* read{nullptr};
    const LabFloorPlan* labFloor{nullptr};
    const LabUnit* unit{nullptr};
};

inline WaySource SourceOf(const InteriorReplan& replan, std::uint32_t floor,
                          const RoomPlan& room) {
    WaySource source;
    source.labFloor = FloorPlanOf(replan, floor);
    if (source.labFloor == nullptr) {
        return source;
    }
    source.read = &replan.reads.at(replan.floorRead.at(floor));
    if (room.unit.has_value() && *room.unit < source.labFloor->units.size()) {
        source.unit = &source.labFloor->units.at(*room.unit);
    }
    return source;
}

// The way out of `room`'s spot `spot` - a spot past the last, its door - as
// the view walks it (`WayOutOf`).
inline std::vector<NavPoint> WayOf(const InteriorReplan& replan, std::uint32_t floor,
                                   const RoomPlan& room, std::size_t spot) {
    return WayOutOf(replan, floor, room, spot);
}

// The sim room a floor's room is, or null.
inline const sim::Room* SimRoomOf(const sim::Building& building, const RoomPlan& room) {
    for (const sim::Room& candidate : building.rooms) {
        if (candidate.id == room.room) {
            return &candidate;
        }
    }
    return nullptr;
}

inline constexpr std::array kFilledStores{
    sim::RoomKind::Bar,        sim::RoomKind::Diner,  sim::RoomKind::Shop,
    sim::RoomKind::ChargingBay, sim::RoomKind::RepairShop, sim::RoomKind::Arcade,
    sim::RoomKind::Clinic,     sim::RoomKind::BlackMarket, sim::RoomKind::VacantStore};

inline constexpr std::array kFilledTrades{"Smelting", "Assembly", "Service",
                                          "Kitchen",  "Server",   "Office"};

// A building of `style` filled the way the simulation fills one (tasks S5b,
// S5c): rooms read off the architect's plan - a workplace's open zones as
// generation cuts them (`WorkspaceRoomsOfFloor`, a bar opened in the
// ground floor's second), a habitat's ground-floor shops and the homes of
// its floors (`HomesOfFloor`) - so every plan shape is laid out and walked,
// whatever the test cities happen to hold. A workplace's rooms save no unit
// (generation leaves it 0), a habitat's their own.
inline sim::Building Filled(sim::BuildingStyle style, sim::BuildingKind kind,
                            std::uint32_t floors) {
    sim::Building building;
    building.id = sim::EntityId{17};
    building.kind = kind;
    building.style = style;
    building.floors = floors;
    std::uint64_t next = 1000;
    const auto add = [&](std::uint32_t floor, sim::RoomKind roomKind, std::string name,
                         std::uint32_t capacity, sim::ApartmentClass apartment,
                         std::uint32_t unit) {
        building.rooms.push_back({.id = sim::EntityId{next++},
                                  .name = std::move(name),
                                  .kind = roomKind,
                                  .floor = floor,
                                  .capacity = capacity,
                                  .apartmentClass = apartment,
                                  .unit = unit});
    };
    const KitParams plan =
        kind == sim::BuildingKind::Workplace
            ? WorkplacePlanParams(building)
            : HabitatPlanParams(building, std::array<std::uint16_t, 4>{40, 30, 20, 10});
    const LabInterior interior = PlanInterior(plan);
    for (const LabFloorPlan& floorPlan : interior.floors) {
        const std::uint32_t floor = floorPlan.floor;
        if (floor >= floors) {
            break;
        }
        if (kind == sim::BuildingKind::Workplace) {
            std::uint32_t index = 0;
            for ([[maybe_unused]] const std::size_t zone :
                 WorkspaceRoomsOfFloor(building, floorPlan)) {
                const bool bar = floor == 0 && index == 1;
                add(floor, bar ? sim::RoomKind::Bar : sim::RoomKind::Workspace,
                    std::string(kFilledTrades.at((floor + index) % kFilledTrades.size())) +
                        " floor",
                    6, sim::ApartmentClass::None, 0);
                ++index;
            }
        } else if (floor == 0) {
            std::uint32_t index = 0;
            for (std::size_t unit = 0; unit < floorPlan.units.size(); ++unit) {
                if (IsShop(floorPlan.units[unit].kind)) {
                    add(floor, kFilledStores.at(index % kFilledStores.size()), "Store", 10,
                        sim::ApartmentClass::None, static_cast<std::uint32_t>(unit));
                    ++index;
                }
            }
        } else {
            for (const auto& [unit, apartment] : HomesOfFloor(building, floorPlan, floor)) {
                add(floor, sim::RoomKind::Apartment, "Home", 2, apartment,
                    static_cast<std::uint32_t>(unit));
            }
        }
    }
    return building;
}

}  // namespace mechapunk
