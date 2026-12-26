#pragma once

// REQ-285
// How simply a building is drawn, from its distance to the camera
// (specs/005-building-lod/data-model.md "Level"): with everything it has, without
// its trim and small clutter, or as a few boxes with facade tiles. A building
// goes to a simpler level a little further out than it comes back, so it never
// switches back and forth. Lengths in metres.

#include <cstdint>
#include <optional>

#include <glm/ext/vector_float3.hpp>

namespace mechapunk {

enum class BuildingLevel : std::uint8_t { Full, Medium, Simple };

struct LevelDistances {
    float medium{100.0F};  // From here on a building may lose its trim.
    float simple{400.0F};  // From here on it may be boxes.
    // Going out, a building changes this many times further away.
    float margin{1.1F};
};

// From a point to the nearest point of a box; 0 inside it.
[[nodiscard]] float DistanceToBox(glm::vec3 point, glm::vec3 minimum, glm::vec3 maximum);

// The level at `distance`. `before` is the level the building had, none when it
// is drawn for the first time; `hasSimple` whether it has a simple form.
[[nodiscard]] BuildingLevel LevelAt(float distance, std::optional<BuildingLevel> before, bool hasSimple,
                                    const LevelDistances& distances = {});

}  // namespace mechapunk
