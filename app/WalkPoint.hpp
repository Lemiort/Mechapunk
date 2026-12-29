#pragma once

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
};

}  // namespace mechapunk
