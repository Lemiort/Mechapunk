#pragma once

// REQ-155
// Several copies of a model as one: a car's sixteen seats or its eight closed
// door leaves are then one draw to queue instead of many. Every level of
// detail of the model is kept, with the same triangles.

#include <span>

#include "ModelLoader.hpp"
#include "Sockets.hpp"

namespace mechapunk {

// A copy at each socket, given in the model's own units.
[[nodiscard]] ModelData JoinedCopies(const ModelData& model, std::span<const Socket> places);

}  // namespace mechapunk
