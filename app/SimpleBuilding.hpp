#pragma once

// REQ-288
// The simple form of a building, drawn far away
// (specs/005-building-lod/data-model.md "SimpleForm"): its walls as rectangles
// with facade tiles, a roof on every block, and as boxes what stands on the
// roofs, hangs on the walls or glows. Made from the plan and the pieces of the
// full building. Plain data; lengths in metres, centred on the lot.

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "FacadeKinds.hpp"
#include "FacadeTiles.hpp"
#include "KitLook.hpp"

namespace mechapunk {

struct SimpleWall {
    FacadeWall wall;
    std::uint32_t facade{};  // Which of Facades::walls it is.
    std::uint32_t tile{};    // Its place in the catalogue.
};

struct SimpleForm {
    std::vector<SimpleWall> walls;
    std::vector<KitDraw> boxes;       // Roofs, parapets, roof gear, walkways.
    std::vector<KitDraw> lights;      // Neon, signs, beacons.
    std::vector<KitDraw> loosePanes;  // Glass without a tile, with its room.
};

// Whether the simple form draws the piece by itself, so that no tile shows it.
[[nodiscard]] bool HasOwnBox(const KitParams& params, std::span<const Mass> masses, const KitPiece& piece);

// Nothing when a wall has no tile: the building then stays at the medium level.
[[nodiscard]] std::optional<SimpleForm> MakeSimpleForm(const KitParams& params, std::span<const KitPiece> pieces,
                                                       const Facades& facades, const TileCatalogue& tiles,
                                                       const KitMeshes& meshes);

}  // namespace mechapunk
