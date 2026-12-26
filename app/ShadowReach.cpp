// REQ-282
// See ShadowReach.hpp.

#include "ShadowReach.hpp"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>

namespace mechapunk {
namespace {

// A long shadow is looked at in pieces, each about as long as this many times
// its box, so that one falling across the view's corner does not count.
constexpr float kPieceBoxes = 4.0F;
constexpr int kMostPieces = 16;

Bounds Moved(const Bounds& box, glm::vec3 by) {
    return {.min = box.min + by, .max = box.max + by};
}

}  // namespace

ShadowReach::ShadowReach(const glm::mat4& viewProjection, glm::vec3 lightWay)
    : frustum_(Frustum::FromViewProjection(viewProjection)), lightWay_(lightWay) {}

bool ShadowReach::Needs(const Bounds& box) const {
    if (frustum_.Intersects(box)) {
        return true;
    }
    if (lightWay_.y >= 0.0F || box.max.y <= 0.0F) {
        return lightWay_.y >= 0.0F;  // Light that never comes down: keep it.
    }
    // As far as the light takes from the box's top to the ground.
    const float length = box.max.y / -lightWay_.y;
    const float piece = kPieceBoxes * glm::distance(box.min, box.max);
    const int pieces = std::clamp(static_cast<int>(std::ceil(length / piece)), 1, kMostPieces);
    for (int index = 0; index < pieces; ++index) {
        const float step = length / static_cast<float>(pieces);
        Bounds along = Moved(box, lightWay_ * (step * static_cast<float>(index)));
        along.Grow(Moved(box, lightWay_ * (step * static_cast<float>(index + 1))));
        if (frustum_.Intersects(along)) {
            return true;
        }
    }
    return false;
}

}  // namespace mechapunk
