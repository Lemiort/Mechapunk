#pragma once

// REQ-359
// What furniture and goods are made of: the colours and the finish of each
// mesh inside a building, so that a table is wood, a basin ceramic and a box
// cardboard, and only glass and bare metal mirror the room. Bare wood shows its
// grain and cardboard its fibres; painted wood is plain (REQ-360).

#include <cstdint>
#include <optional>

#include <glm/ext/vector_float3.hpp>

#include "BuildingKit.hpp"
#include "Finish.hpp"

namespace mechapunk {

struct Made {
    glm::vec3 color{1.0F};
    Finish finish{Finish::Matte};
    Pattern pattern{Pattern::None};
};
// The body of a piece of furniture or of a thing in store; `index` picks one
// of its few colours. Nothing for what belongs to the building itself.
[[nodiscard]] std::optional<Made> MadeOf(Ornament ornament, std::uint32_t index);
// The finish of its second part (`<name>_soft.obj`) where that is print or
// plastic; nothing where it is fabric.
[[nodiscard]] std::optional<Finish> PrintOf(Ornament ornament);

}  // namespace mechapunk
