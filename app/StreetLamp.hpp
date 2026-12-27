#pragma once

// REQ-260
// The light a street lamp throws on the ground, as the city and the viewer
// both light it.

#include <glm/ext/vector_float3.hpp>

#include "GameRenderer.hpp"
#include "Light.hpp"

namespace mechapunk {

// Where the bulb hangs, in meters from the foot of the lamp.
inline constexpr glm::vec3 kStreetLampBulbMeters{0.0F, 5.82F, 1.45F};
inline constexpr float kStreetLampCutoff = 62.0F;
inline constexpr glm::vec3 kStreetLampColor{1.2F, 0.94F, 0.6F};

// The spot under a bulb at `bulb` (world units), dark until it is given a
// color. As bright under the lamp as the lamps were before they fell off with
// distance: the pavement is the bulb's height away.
[[nodiscard]] inline SpotLight StreetLampSpot(const glm::vec3& bulb) {
    return SpotLight(bulb.x, 0.0F, bulb.z, 0.0F, 0.0F, 0.0F, bulb.x, bulb.y, bulb.z, kStreetLampCutoff,
                     WorldIntensity(bulb.y * bulb.y));
}

}  // namespace mechapunk
