#pragma once

// Which point light of the scene shines for which neon sign. The scene can add
// lights but not remove them, so the light of a removed building waits, dark,
// for the next sign. Plain data, so the tests read the rule without a renderer.

#include <algorithm>
#include <cstddef>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "mechapunk/sim/City.hpp"

namespace mechapunk {

struct NeonLight {
    std::size_t lightIndex{};
    glm::vec3 color{0.0F};
    sim::EntityId building;
    glm::vec3 position{0.0F};
    sim::EntityId unit{};
    // Its building was removed: the light stays in the scene, dark and
    // out of sight, until a new sign takes it over.
    bool retired{false};
};

// Gives `sign` the light of a removed building, or else the scene's next one,
// `sign.lightIndex`: true when the scene has to add it.
// REQ-040
[[nodiscard]] inline bool LightSign(std::vector<NeonLight>& lights, NeonLight sign) {
    const auto spare = std::ranges::find(lights, true, &NeonLight::retired);
    if (spare == lights.end()) {
        lights.push_back(sign);
        return true;
    }
    sign.lightIndex = spare->lightIndex;
    *spare = sign;
    return false;
}

// Frees the lights of a building that is gone.
// REQ-040
inline void RetireLights(std::vector<NeonLight>& lights, sim::EntityId building) {
    for (NeonLight& light : lights) {
        light.retired = light.retired || light.building == building;
    }
}

}  // namespace mechapunk
