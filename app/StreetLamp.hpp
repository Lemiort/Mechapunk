#pragma once

// REQ-260
// The light a street lamp throws on the ground, as the city and the viewer
// both light it.

#include <optional>

#include <glm/ext/vector_float3.hpp>

#include "GameRenderer.hpp"
#include "Light.hpp"

namespace mechapunk {

// Where the bulb hangs, in meters from the foot of the lamp.
inline constexpr glm::vec3 kStreetLampBulbMeters{0.0F, 5.82F, 1.45F};
inline constexpr float kStreetLampCutoff = 62.0F;
inline constexpr glm::vec3 kStreetLampColor{1.2F, 0.94F, 0.6F};

// A bulb that shines straight down on the floor `above` below it (world units).
struct HungLamp {
    glm::vec3 bulb{0.0F};
    float above{};
    // A floodlight shines on a point `above` away instead.
    std::optional<glm::vec3> aim;
    glm::vec3 color{kStreetLampColor};
    float cutoff{kStreetLampCutoff};
};

// The spot under a lamp, dark until it is given a color. As bright under the
// lamp as the lamps were before they fell off with distance.
[[nodiscard]] inline SpotLight StreetLampSpot(const HungLamp& lamp) {
    const glm::vec3& bulb = lamp.bulb;
    const glm::vec3 at = lamp.aim.value_or(glm::vec3{bulb.x, 0.0F, bulb.z});
    return SpotLight(at.x, at.y, at.z, 0.0F, 0.0F, 0.0F, bulb.x, bulb.y, bulb.z, lamp.cutoff,
                     WorldIntensity(lamp.above * lamp.above));
}

}  // namespace mechapunk
