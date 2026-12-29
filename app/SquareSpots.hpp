#pragma once

// REQ-311
// Where visitors of the central square sit and stand, and how they walk there:
// the benches' seats, and groups of four who stand and talk. Pure, in meters
// about the middle of the square like CentreLook.hpp.

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

namespace mechapunk {

struct SquareSpot {
    glm::vec3 position{0.0F};  // On the paving.
    float yawDegrees{};        // 0 looks south.
    bool seated{false};
};
inline constexpr std::size_t kTalkers = 4;  // In a group.

// The seats first, then the groups, one after the other: sim::kSquarePlaces in all.
[[nodiscard]] const std::vector<SquareSpot>& SquareSpots();
[[nodiscard]] std::size_t SquareSeatCount();

// The corners at the station's side, where the street's crossings are.
enum class SquareCorner : std::uint8_t { SouthWest, SouthEast };
[[nodiscard]] glm::vec3 CornerPoint(SquareCorner corner);
// From a spot to the corner, round the beds, the benches, the lamps and the
// monument; both ends are in it.
[[nodiscard]] std::vector<glm::vec3> SquareWay(std::size_t spot, SquareCorner corner);

// The same for a robot of that spot that is at `at` on its way to or from the
// crowd, or in it.
[[nodiscard]] std::vector<glm::vec3> SquareWayFrom(glm::vec3 at, std::size_t spot, SquareCorner corner);

// Where the music is: the performer's place first, then those of the crowd
// round it, the front row first, with aisles between them. They look at each
// other.
// REQ-313
[[nodiscard]] const std::vector<SquareSpot>& CrowdSpots();
// From a spot to one of these places, round whatever stands there and round the
// crowd to its own place in it; both ends are in it.
[[nodiscard]] std::vector<glm::vec3> WayToCrowd(std::size_t spot, std::size_t place);

// The spot a robot takes of those not taken: a seat, or a place in a group that
// has somebody to talk to, or a new group. Always the same for the same
// robot and the same taken spots.
[[nodiscard]] std::size_t PickSquareSpot(std::uint64_t robot, const std::vector<bool>& taken);

}  // namespace mechapunk
