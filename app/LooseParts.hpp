#pragma once

// REQ-295
// A body part or garment as a thing of its own, without a robot: its own
// shape in the rest pose, neither turned nor folded, the bottom of its box on
// the ground and the middle over its place. Geometry only, so that the city
// view can draw dropped parts by it once the simulation has them. No graphics
// card is needed.

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "ModelLoader.hpp"
#include "RobotAssets.hpp"

namespace mechapunk {

// One file of a design: its catalogue entry, which names its pictures, and a
// plain mesh in meters.
struct LoosePiece {
    RobotCataloguePart entry;
    ModelData model;
};

struct LooseItem {
    std::vector<LoosePiece> pieces;
    // What was added to the vertices of the files to set the item down.
    glm::vec3 shift{0.0F};
    glm::vec3 size{0.0F};  // Of its box, in meters.
};

// The design of that name in the catalogue of `directory`, or why not.
[[nodiscard]] std::expected<LooseItem, std::string> MakeLooseItem(const RobotCatalogue& catalogue,
                                                                  const std::filesystem::path& directory,
                                                                  std::string_view design);

}  // namespace mechapunk
