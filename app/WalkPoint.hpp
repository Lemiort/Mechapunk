#pragma once

#include <algorithm>
#include <cstdint>

#include <glm/ext/vector_float3.hpp>

#include "mechapunk/sim/Ids.hpp"

namespace mechapunk {

// A point of a robot's walk. Indoor points belong to a building floor.
// Namespace type, so the route-following code (RouteWalks.hpp) and the
// layout tests can build walks without a CityView; `CityView` keeps a
// `WalkPoint` alias over it.
struct WalkPoint {
    glm::vec3 position;
    float spread;  // How far robots fan out across the street, 0 to 1.
    sim::EntityId building;  // None outdoors.
    std::uint32_t floor;
    // So many steps up the flight it is on; less than 0 off the stairs.
    // REQ-352
    float steps{-1.0F};
};

// The floor of a robot `t` of the way from a point on floor `from` to one on
// `to`: on a flight of stairs the one below it, in a lift each floor it passes.
// REQ-340
[[nodiscard]] inline std::uint32_t FloorBetween(std::uint32_t from, std::uint32_t to, float t) {
    const auto low = static_cast<float>(std::min(from, to));
    const auto high = static_cast<float>(std::max(from, to));
    if (high - low <= 1.0F) {
        return std::min(from, to);
    }
    const float up = from < to ? t : 1.0F - t;
    return static_cast<std::uint32_t>(std::clamp(low + ((high - low) * up), low, high));
}

}  // namespace mechapunk
