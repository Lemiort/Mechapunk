#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Props.hpp"
#include "RobotWork.hpp"
#include "mechapunk/sim/City.hpp"

namespace mechapunk {

// Real-world dimensions of every building, in meters.
inline constexpr float kFloorHeightMeters = 3.2F;
inline constexpr float kWallHeightMeters = 2.8F;
inline constexpr float kFootprintWidthMeters = 26.0F;  // Along x.
inline constexpr float kFootprintDepthMeters = 22.0F;  // Along z.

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
    // Shown while the spot is taken: a drink on the table, a meal before one.
    std::optional<PlacedProp> item;
    // Where a robot walks, after the room's entry, to reach the spot.
    std::vector<glm::vec3> approach;
    RobotTask task{RobotTask::None};  // For who works there. REQ-366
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
    // Places for occupants, in the order they are used. In an apartment
    // they go in pairs, one for each sleeper: its bed, then its place by day.
    std::vector<Spot> spots;
    // The last staffSpots spots are for the venue's staff on shift: behind
    // the bar, at the till, by the lifts.
    std::size_t staffSpots{0};
    bool home{false};
    // So many first spots are the best: a shop's guests take them before
    // others, in a workplace its workers. REQ-347 REQ-358
    std::size_t sought{0};
    bool workplace{false};
    // The stock room that is this room's too, as `minimum` and `maximum`.
    // REQ-356
    struct Store {
        glm::vec3 minimum{0.0F};
        glm::vec3 maximum{0.0F};
    };
    std::optional<Store> store;
};

// A point on a robot's way through a building, in floor-plan meters.
struct NavPoint {
    glm::vec3 position{0.0F};
    std::uint32_t floor{};
    bool outside{false};  // On the pavement in front of the building.
    // So many steps up the flight it is on; less than 0 off the stairs.
    // REQ-352
    float steps{-1.0F};
};

}  // namespace mechapunk
