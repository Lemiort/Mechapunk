#pragma once

// REQ-287
// What the facade tiles are photographed from: for each kind of wall that the
// styles can have, the best stretch of a real wall, out of buildings generated
// over all styles, sizes and seeds; and a fingerprint of it, which tells when
// a tile is outdated. No graphics card is needed.

#include <expected>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "FacadeTiles.hpp"

namespace mechapunk {

// The stretch of its wall a tile shows, in window cells and floors.
struct TilePatch {
    int cells{};
    int rows{};
    int firstCell{};
    int firstRow{};
};
[[nodiscard]] TilePatch PatchOf(const FacadeWall& wall);

struct TileExample {
    KitParams params;
    FacadeWall wall;
    TilePatch patch;
    std::vector<KitPiece> pieces;  // What the photograph shows: those at the patch.
    // Of the patch's cells, counted from its lower left one.
    std::vector<WallPane> panes;  // `piece` counts `pieces`.
};

// The buildings the tiles are chosen from; `other` gives as many different
// ones, to check that no kind of wall is missed.
void ForEachExampleBuilding(bool other, const std::function<void(const KitParams&, const std::vector<KitPiece>&,
                                                                 const Facades&)>& use);
[[nodiscard]] std::map<FacadeKind, TileExample> TileExamples();

// `assets` holds shaders/ and models/. Fails on a file that cannot be read.
[[nodiscard]] std::expected<std::string, std::string> FingerprintOf(const TileExample& example,
                                                                    const std::filesystem::path& assets);

}  // namespace mechapunk
