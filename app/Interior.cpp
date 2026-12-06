#include "Interior.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/trigonometric.hpp>

#include "mechapunk/sim/Elevators.hpp"
#include "mechapunk/sim/Venues.hpp"

#include "InteriorKit.hpp"

namespace mechapunk {
namespace {

constexpr vec3 kCoreHall{-9.2F, 0.0F, 0.0F};

constexpr vec3 kStairsFoot{-10.5F, 0.0F, 8.6F};

constexpr vec3 kBesideFoot{-9.2F, 0.0F, 8.6F};

constexpr vec3 kStairsLanding{-10.5F, 0.0F, 3.0F};

constexpr vec3 kBesideLanding{-9.2F, 0.0F, 3.0F};

constexpr vec3 kLobby{-10.5F, 0.0F, kHalfDepth - 0.8F};

constexpr vec3 kLobbyOutside{-10.5F, 0.0F, kHalfDepth + 0.8F};

// The elevator doors' x for two cars (west, east) and for one, and the z they
// stand at.
constexpr float kShaftDoorX[3]{-11.45F, -9.55F, -10.5F};
constexpr float kShaftDoorZ = -1.7F;

// A point of a west core moved to where `core` stands.
vec3 AtCore(vec3 point, sim::CorePlace core) {
    return point + vec3{CoreMiddle(core) - CoreMiddle(sim::CorePlace::West), 0.0F, 0.0F};
}

}  // namespace

std::vector<NavPoint> WayToCore(const RoomPlan& room, std::size_t spot,
                                std::uint32_t floor, sim::CorePlace core) {
    std::vector<NavPoint> way;
    const auto add = [&](vec3 position, std::uint32_t level, bool outside = false) {
        way.push_back({.position = position, .floor = level, .outside = outside});
    };
    if (spot < room.spots.size()) {
        add(room.spots[spot].position, floor);
        const std::vector<vec3>& approach = room.spots[spot].approach;
        for (auto point = approach.rbegin(); point != approach.rend(); ++point) {
            add(*point, floor);
        }
    }
    for (std::size_t index = room.entry.size(); index-- > 0;) {
        add(room.entry[index], floor, room.streetDoor && index == 0);
    }
    if (!room.streetDoor) {
        add(AtCore(kCoreHall, core), floor);
    }
    return way;
}

std::vector<NavPoint> Flights(std::uint32_t from, std::uint32_t to, sim::CorePlace core) {
    std::vector<NavPoint> way;
    const auto add = [&](vec3 position, std::uint32_t level) {
        way.push_back({.position = AtCore(position, core), .floor = level, .outside = false});
    };
    if (from == to) {
        return way;
    }
    // Down: off each flight at its foot, round it to the landing, and down the
    // next. Up is the same points the other way.
    const std::uint32_t top = std::max(from, to);
    const std::uint32_t bottom = std::min(from, to);
    add(kStairsLanding, top);
    for (std::uint32_t level = top; level-- > bottom;) {
        add(kStairsFoot, level);
        if (level > bottom) {
            add(kBesideFoot, level);
            add(kBesideLanding, level);
            add(kStairsLanding, level);
        }
    }
    if (from < to) {
        std::ranges::reverse(way);
    }
    return way;
}

NavPoint ElevatorDoor(std::uint32_t cars, std::uint32_t car, std::uint32_t floor,
                      sim::CorePlace core) {
    const float x = cars >= 2 ? (car == 0 ? kShaftDoorX[0] : kShaftDoorX[1]) : kShaftDoorX[2];
    return {.position = AtCore({x, 0.0F, kShaftDoorZ + 0.7F}, core),
            .floor = floor,
            .outside = false};
}

std::vector<NavPoint> WayOut(const RoomPlan& room, std::size_t spot,
                             std::uint32_t floor, sim::CorePlace core) {
    std::vector<NavPoint> way = WayToCore(room, spot, floor, core);
    const auto add = [&](vec3 position, std::uint32_t level, bool outside = false) {
        way.push_back({.position = AtCore(position, core), .floor = level, .outside = outside});
    };
    if (room.streetDoor) {
        // Along the shop fronts to the lobby door.
        add(kLobbyOutside, 0, true);
        return way;
    }
    // Through the core and down one flight a floor.
    if (floor == 0) {
        add(kBesideFoot, 0);
    } else {
        for (const NavPoint& point : Flights(floor, 0, core)) {
            way.push_back(point);
        }
    }
    add(kLobby, 0);
    add(kLobbyOutside, 0, true);
    return way;
}

FloorPlan PlanFloor(const sim::Building& building, std::uint32_t floor) {
    std::vector<const sim::Room*> rooms;
    for (const sim::Room& room : building.rooms) {
        if (room.floor == floor) {
            rooms.push_back(&room);
        }
    }
    FloorPlan plan;
    plan.elevatorCars = sim::CarsOf(building.floors, sim::ElevatorRules{});
    const Layout layout{.plate = sim::PlateOf(building, floor),
                        .core = sim::CoreOf(building.style)};
    if (layout.plate.plant) {
        PlantFloor(plan, layout);
    } else if (building.kind == sim::BuildingKind::Workplace) {
        WorkplaceFloor(plan, layout, rooms, floor == 0);
    } else if (floor == 0) {
        StoreFloor(plan, layout, rooms);
    } else {
        HomeFloor(plan, layout, rooms);
    }
    return plan;
}

}  // namespace mechapunk
