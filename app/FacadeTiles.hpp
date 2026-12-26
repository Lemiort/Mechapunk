#pragma once

// REQ-287
// The catalogue of the facade tiles shipped in assets/textures/facades
// (specs/005-building-lod/contracts/facade-tiles.md): a photograph of up to 4
// by 4 window cells for each kind of wall. mechapunk-facade-bake makes them.
// No graphics card is needed here.

#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "FacadeKinds.hpp"

namespace mechapunk {

inline constexpr int kTileCatalogueVersion = 1;
inline constexpr int kTileCells = 4;
inline constexpr int kCellTexels = 64;
inline constexpr int kTileTexels = kTileCells * kCellTexels;
inline constexpr int kTilesAcross = 8;  // In the pictures.

// The kinds of wall that share a tile: the room behind the panes is not in the
// tile, as the shader draws it.
[[nodiscard]] FacadeKind TileKindOf(FacadeKind kind);
// Walkway sides and open parking decks have none: their pieces are drawn.
[[nodiscard]] constexpr bool NeedsTile(const FacadeKind& kind) { return !kind.walkway && kind.block != MassKind::Open; }
// Such as "point tower: ribbon, glazed".
[[nodiscard]] std::string NameOf(const FacadeKind& kind);

struct Tile {
    FacadeKind kind;  // One of TileKindOf's.
    // Its lower left texel, from the pictures' lower left corner.
    int x{};
    int y{};
    int cellsAcross{};
    int cellsUp{};
    std::string fingerprint;  // Of everything it was made from (FacadeExamples.hpp).
};

struct TileCatalogue {
    std::vector<Tile> tiles;  // Sorted by kind.
    // The tile of a wall of this kind, by its place in `tiles`.
    [[nodiscard]] std::optional<std::uint32_t> Find(const FacadeKind& kind) const;
};

// Fails on a file that cannot be read, is of another version or not sorted.
[[nodiscard]] std::expected<TileCatalogue, std::string> ReadTileCatalogue(const std::filesystem::path& file);
[[nodiscard]] std::expected<void, std::string> WriteTileCatalogue(const TileCatalogue& catalogue,
                                                                  const std::filesystem::path& file);

}  // namespace mechapunk
