#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Props.hpp"
#include "Plates.hpp"
#include "mechapunk/sim/City.hpp"

namespace mechapunk {

// Real-world dimensions of every building, in meters.
inline constexpr float kFloorHeightMeters = 3.2F;
inline constexpr float kWallHeightMeters = 2.8F;
inline constexpr float kFootprintWidthMeters = 26.0F;  // Along x.
inline constexpr float kFootprintDepthMeters = 22.0F;  // Along z.

// An axis-aligned box of wall, window glass or floor finish.
struct WallBox {
    glm::vec3 minimum{0.0F};
    glm::vec3 maximum{0.0F};
    glm::vec3 color{1.0F};
    bool glass{false};
};

struct PlacedProp {
    PropKind kind{};
    glm::vec3 position{0.0F};
    float yawDegrees{};  // Rotation of the prop's +z front around +y.
    glm::vec3 tint{1.0F};
};

// Where a robot in a room stands, sits or lies.
struct Spot {
    glm::vec3 position{0.0F};
    float yawDegrees{};
    Pose pose{Pose::Standing};
    // Shown while the spot is taken: a drink on the table, a basket in hand.
    std::optional<PlacedProp> item;
    // Where a robot walks, after the room's entry, to reach the spot.
    std::vector<glm::vec3> approach;
};

// A ceiling lamp. Lamps of a sim room light up while the room is in use;
// lamps of corridors and the core (no room) are always on.
struct Lamp {
    glm::vec3 position{0.0F};  // The bulb, just under the shade.
    sim::EntityId room;
};

struct RoomPlan {
    sim::EntityId room;
    // The plan unit the room stands in (`RoomUnitsOf`, FloorRooms.hpp);
    // none where its floor holds none for it.
    std::optional<std::uint32_t> unit;
    glm::vec3 minimum{0.0F};
    glm::vec3 maximum{0.0F};
    // Places for occupants, in the order they are used. In an apartment the
    // first is the bed and the second the sofa.
    std::vector<Spot> spots;
    // The last staffSpots spots are for the venue's staff on shift: behind
    // the bar, at the till, by the lifts.
    std::size_t staffSpots{0};
    bool home{false};
    // The way in, from the floor's corridor or, with `streetDoor`, from the
    // pavement outside the room's own door.
    std::vector<glm::vec3> entry;
    bool streetDoor{false};
};

// A point on a robot's way through a building, in floor-plan meters.
struct NavPoint {
    glm::vec3 position{0.0F};
    std::uint32_t floor{};
    bool outside{false};  // On the pavement in front of the building.
};

// The interior of one floor: walls with doors and windows, furniture, and the
// sim rooms laid out on it, in the shape of the floor's plate
// (Plates.hpp): the core at its place, rooms along the sides of
// its arms, outside walls along its outline. Coordinates are meters from the building's center
// with y = 0 on the floor. The same building and floor always give the same
// plan, so nothing about it needs saving.
struct FloorPlan {
    std::vector<WallBox> boxes;
    std::vector<PlacedProp> props;
    std::vector<RoomPlan> rooms;
    std::vector<Lamp> lamps;
    // How many elevator cars the building has (0, 1 or 2): the core draws
    // that many shafts and doors. Set before the floor is laid out.
    std::uint32_t elevatorCars{0};
};

[[nodiscard]] FloorPlan PlanFloor(const sim::Building& building,
                                  std::uint32_t floor);

// The way from spot `spot` of `room`, on `floor`, out through its door, the
// corridor and down the stairs to the pavement in front of the lobby door.
// A spot past the last starts at the room's door. `core` is where the
// building's core stands (CoreOf its style): the stairs and the lobby
// are there.
[[nodiscard]] std::vector<NavPoint> WayOut(const RoomPlan& room, std::size_t spot,
                                           std::uint32_t floor, CorePlace core);

// The way from spot `spot` of `room` to the core of its floor: through the
// room's door and the corridor to the core hall, which `WayOut` goes on from
// (a room with its own street door goes to the pavement instead and has no
// core to reach).
[[nodiscard]] std::vector<NavPoint> WayToCore(const RoomPlan& room, std::size_t spot,
                                              std::uint32_t floor, CorePlace core);

// The stair points between two floors, down from the first to the second or up
// from it: off the landing of `from`, round each flight to the next. Nothing
// when the floors are the same.
[[nodiscard]] std::vector<NavPoint> Flights(std::uint32_t from, std::uint32_t to,
                                            CorePlace core);

// The point in front of car `car`'s doors on a floor of a building with `cars`
// cars (one car's doors stand mid-core, two cars' doors apart).
[[nodiscard]] NavPoint ElevatorDoor(std::uint32_t cars, std::uint32_t car,
                                    std::uint32_t floor, CorePlace core);

}  // namespace mechapunk
