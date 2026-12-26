// REQ-287
// The facade tiles in assets/textures/facades: present for every kind of wall,
// made from today's walls, and laid out without overlaps
// (specs/005-building-lod/contracts/facade-tiles.md "Tests").

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "FacadeExamples.hpp"
#include "FacadeTiles.hpp"

namespace {

const std::filesystem::path kAssets{MECHAPUNK_ASSET_DIR};
const std::filesystem::path kFacades = kAssets / "textures" / "facades";
constexpr const char* kBake = "bake them again, in build/build/Release: mechapunk-facade-bake --out ../../../assets/textures/facades";

mechapunk::TileCatalogue Catalogue() {
    auto read = mechapunk::ReadTileCatalogue(kFacades / "facades.json");
    EXPECT_TRUE(read.has_value()) << read.error();
    return read.value_or(mechapunk::TileCatalogue{});
}

// Width and height from a PNG's header.
std::pair<int, int> SizeOf(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    std::array<unsigned char, 24> head{};
    in.read(reinterpret_cast<char*>(head.data()), head.size());
    EXPECT_TRUE(in.good()) << file;
    const auto number = [&](std::size_t at) { return (head.at(at) << 24) | (head.at(at + 1) << 16) | (head.at(at + 2) << 8) | head.at(at + 3); };
    return {number(16), number(20)};
}

}  // namespace

TEST(FacadeTiles, AreCurrent) {
    const auto catalogue = Catalogue();
    const auto examples = mechapunk::TileExamples();
    EXPECT_EQ(catalogue.tiles.size(), examples.size()) << kBake;
    for (const auto& [kind, example] : examples) {
        const auto tile = catalogue.Find(kind);
        const auto fingerprint = mechapunk::FingerprintOf(example, kAssets);
        ASSERT_TRUE(fingerprint.has_value()) << fingerprint.error();
        ASSERT_TRUE(tile.has_value()) << mechapunk::NameOf(kind) << " has no tile; " << kBake;
        EXPECT_EQ(catalogue.tiles[*tile].fingerprint, *fingerprint) << "the tile of " << mechapunk::NameOf(kind) << " is outdated; " << kBake;
    }
}

TEST(FacadeTiles, CoverEveryStyle) {
    const auto catalogue = Catalogue();
    std::set<mechapunk::FacadeKind> missing;
    mechapunk::ForEachExampleBuilding(true, [&](const mechapunk::KitParams&, const std::vector<mechapunk::KitPiece>&, const mechapunk::Facades& facades) {
        for (const auto& wall : facades.walls) {
            if (NeedsTile(wall.kind) && !catalogue.Find(wall.kind)) {
                missing.insert(mechapunk::TileKindOf(wall.kind));
            }
        }
    });
    for (const auto& kind : missing) {
        ADD_FAILURE() << mechapunk::NameOf(kind) << " has no tile";
    }
}

TEST(FacadeTiles, CatalogueIsSound) {
    const auto catalogue = Catalogue();
    const auto [width, height] = SizeOf(kFacades / "facades_base.png");
    EXPECT_EQ(SizeOf(kFacades / "facades_surface.png"), std::pair(width, height));
    EXPECT_EQ(SizeOf(kFacades / "facades_panes.png"), std::pair(2 * width, height));
    std::set<std::pair<int, int>> places;
    for (const auto& tile : catalogue.tiles) {
        SCOPED_TRACE(mechapunk::NameOf(tile.kind));
        EXPECT_EQ(tile.x % mechapunk::kTileTexels, 0);
        EXPECT_EQ(tile.y % mechapunk::kTileTexels, 0);
        EXPECT_TRUE(places.emplace(tile.x, tile.y).second);
        EXPECT_TRUE(tile.x >= 0 && tile.x + mechapunk::kTileTexels <= width);
        EXPECT_TRUE(tile.y >= 0 && tile.y + mechapunk::kTileTexels <= height);
        EXPECT_TRUE(tile.cellsAcross >= 1 && tile.cellsAcross <= mechapunk::kTileCells);
        EXPECT_TRUE(tile.cellsUp >= 1 && tile.cellsUp <= mechapunk::kTileCells);
    }
}
