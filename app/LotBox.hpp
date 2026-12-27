#pragma once

// A building's lot in the world and the box a click meets it by. Plain
// geometry, so the tests read it without a window.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>

#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Land.hpp"

namespace mechapunk {

struct Ray {
    glm::vec3 origin{0.0F};
    glm::vec3 direction{0.0F, 0.0F, -1.0F};  // Normalized.
};

struct WorldBox {
    glm::vec3 minimum{0.0F};
    glm::vec3 maximum{0.0F};
};

// The distance along the ray to where it enters `box`; none when it misses.
[[nodiscard]] inline std::optional<float> EntryOf(const Ray& ray, const WorldBox& box) {
    float enter = 0.0F;
    float exit = std::numeric_limits<float>::max();
    for (int axis = 0; axis < 3; ++axis) {
        const float origin = ray.origin[axis];
        const float direction = ray.direction[axis];
        if (std::abs(direction) < 1e-6F) {
            if (origin < box.minimum[axis] || origin > box.maximum[axis]) {
                return std::nullopt;
            }
            continue;
        }
        float nearSide = (box.minimum[axis] - origin) / direction;
        float farSide = (box.maximum[axis] - origin) / direction;
        if (nearSide > farSide) {
            std::swap(nearSide, farSide);
        }
        enter = std::max(enter, nearSide);
        exit = std::min(exit, farSide);
        if (enter > exit) {
            return std::nullopt;
        }
    }
    return enter;
}

// The middle of a building's lot on the ground: the centre of the LotRect its
// frontage stands on, `unit` world units to the metre.
// REQ-124
[[nodiscard]] inline glm::vec3 LotCenterOnGround(const sim::City& city, const sim::Building& building, float unit) {
    const sim::LandRect lot = sim::LotRect(city, building.frontage, building.lotWidth, building.lotDepth);
    return {static_cast<float>(lot.x0 + lot.x1) * 0.5F * unit, 0.0F,
            static_cast<float>(lot.z0 + lot.z1) * 0.5F * unit};
}

// Half a lot along the world's x and z: its width runs along its street, so the
// two swap when the front faces +x or -x (facing 1 and 3).
[[nodiscard]] inline glm::vec2 HalfExtentsXZ(float halfWidth, float halfDepth, std::uint8_t facing) {
    return facing == 1 || facing == 3 ? glm::vec2{halfDepth, halfWidth} : glm::vec2{halfWidth, halfDepth};
}

// The box over a whole lot, `height` up from the ground.
// REQ-124
[[nodiscard]] inline WorldBox LotBox(glm::vec3 center, float halfWidth, float halfDepth, std::uint8_t facing,
                                     float height) {
    const glm::vec2 half = HalfExtentsXZ(halfWidth, halfDepth, facing);
    return {.minimum = center - glm::vec3{half.x, 0.0F, half.y},
            .maximum = center + glm::vec3{half.x, height, half.y}};
}

}  // namespace mechapunk
