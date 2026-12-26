#pragma once

// REQ-282
// REQ-155
// What a picture needs of the things that move: those in the camera's view and
// those outside it whose shadow may fall into it. Everything else can be left
// out without a pixel changing.

#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>

#include "Bounds.hpp"

namespace mechapunk {

class ShadowReach {
public:
    // `lightWay` is the way the sun's light travels, the only light with
    // shadows; its shadows end on the ground, at height 0.
    ShadowReach(const glm::mat4& viewProjection, glm::vec3 lightWay);

    // False only when neither the box nor its shadow can be seen.
    [[nodiscard]] bool Needs(const Bounds& box) const;

private:
    Frustum frustum_;
    glm::vec3 lightWay_;
};

}  // namespace mechapunk
