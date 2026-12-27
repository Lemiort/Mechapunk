#pragma once

// REQ-261
// The light of a train's lamps, as the city and the viewer both light it.

#include <glm/ext/vector_float3.hpp>

namespace mechapunk {

// The head lamps: a cool white beam down onto the rails ahead, narrow, since a
// spot light reaches on as far as its cone does.
inline constexpr glm::vec3 kHeadlampColor{1.1F, 1.05F, 0.95F};
inline constexpr float kHeadlampCutoff = 14.0F;
// A car's saloon lamp: the warm light of the lamps in the city's rooms.
inline constexpr glm::vec3 kSaloonLampColor{1.0F, 0.8F, 0.55F};
// How bright a room's lamp or a saloon's shows a white surface one world unit away.
inline constexpr float kLampPower = 0.009F;

}  // namespace mechapunk
