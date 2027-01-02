#pragma once

// Where a walking robot is drawn; `CityView` keeps a `Placement` alias over it.

#include <cstdint>

#include <glm/ext/vector_float3.hpp>

#include "mechapunk/sim/Ids.hpp"

namespace mechapunk {

struct RobotPlacement {
    glm::vec3 position;
    glm::vec3 direction;
    sim::EntityId building;  // None outdoors.
    std::uint32_t floor{};
    // Boarding or riding a train: drawn life size, standing once aboard -
    // or sitting, on a seat or in the cab (task T, step T4).
    bool aboard{false};
    bool riding{false};
    bool seated{false};
    float speed{};  // On its walk, in world units a minute.
    int climb{0};   // 1 up stairs, -1 down; `steps` up them. REQ-352
    float steps{};
};

}  // namespace mechapunk
