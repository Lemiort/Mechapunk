#pragma once

// REQ-260
// The plain boxes that stand in the viewer for the items no model was made
// for (specs/006-object-viewer/data-model.md "Placeholder"). The game draws
// none of them, and nothing of it includes this.

#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "ObjectDraws.hpp"
#include "mechapunk/sim/Items.hpp"

namespace mechapunk {

// Width, height and depth in meters; zero for the kinds that have a model.
[[nodiscard]] glm::vec3 PlaceholderSize(sim::ItemKind kind);
// The box of that size on the ground, in a neutral color.
[[nodiscard]] std::vector<ObjectDraw> PlaceholderDraws(sim::ItemKind kind);

}  // namespace mechapunk
