#pragma once

// REQ-331
// The box round the selected room of the open floor: the twelve edges of the
// space it takes, so that what belongs to it is told from what is next door.

#include <algorithm>
#include <array>
#include <cstddef>

#include <glm/ext/vector_float3.hpp>

namespace mechapunk {

struct BoxEdge {
    glm::vec3 minimum;
    glm::vec3 maximum;
};

// How thick the edges are, in metres, seen from `distance` metres: thin bars
// close by, and still a line on the screen from far away.
[[nodiscard]] constexpr float BoxEdgeThickness(float distance) { return std::clamp(distance * 0.0022F, 0.04F, 0.6F); }

// Each edge a bar of `thickness` with its middle on the edge of the box.
[[nodiscard]] inline std::array<BoxEdge, 12> BoxEdges(const glm::vec3& minimum, const glm::vec3& maximum, float thickness) {
    std::array<BoxEdge, 12> edges;
    const glm::vec3 half{thickness * 0.5F, thickness * 0.5F, thickness * 0.5F};
    std::size_t next = 0;
    for (int axis = 0; axis < 3; ++axis) {
        for (int corner = 0; corner < 4; ++corner) {
            glm::vec3 from = minimum;
            const int second = (axis + 1) % 3;
            const int third = (axis + 2) % 3;
            from[second] = (corner & 1) != 0 ? maximum[second] : minimum[second];
            from[third] = (corner & 2) != 0 ? maximum[third] : minimum[third];
            glm::vec3 to = from;
            to[axis] = maximum[axis];
            edges.at(next++) = {.minimum = from - half, .maximum = to + half};
        }
    }
    return edges;
}

}  // namespace mechapunk
