// REQ-285
// The outside walls of a building and the window cells its panes lie in
// (FacadeKinds.hpp), over every style and a range of sizes and seeds.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <tuple>
#include <vector>

#include <glm/geometric.hpp>

#include "BuildingKit.hpp"
#include "FacadeKinds.hpp"

using mechapunk::Facades;
using mechapunk::FacadeWall;
using mechapunk::KitParams;
using mechapunk::KitPiece;
using mechapunk::LabStyle;
using mechapunk::PieceKind;
using mechapunk::WindowRoom;

namespace {

WindowRoom RoomOf(std::uint32_t floor) {
    return floor == 0 ? WindowRoom::Shop : WindowRoom::Home;
}

bool IsPane(const KitPiece& piece) {
    return piece.kind == PieceKind::Glass || piece.kind == PieceKind::Panorama;
}

// Every style at its smallest, its middle and its biggest, for a few seeds.
void ForEachBuilding(const std::function<void(const KitParams&, const std::vector<KitPiece>&, const Facades&)>& check) {
    for (int index = 0; index < mechapunk::kLabStyles; ++index) {
        const auto style = static_cast<LabStyle>(index);
        const auto& rules = mechapunk::RulesOf(style);
        for (const int size : {0, 1, 2}) {
            for (const std::uint64_t seed : {1U, 2U, 5U}) {
                const auto between = [size](auto low, auto high) { return low + (((high - low) * static_cast<decltype(low)>(size)) / 2); };
                KitParams params = mechapunk::DefaultsOf(style);
                params.lotWidth = between(rules.minWidth, rules.maxWidth);
                params.lotDepth = between(rules.minDepth, rules.maxDepth);
                params.floors = between(rules.minFloors, rules.maxFloors);
                params.seed = seed;
                const auto pieces = mechapunk::GenerateBuilding(params);
                SCOPED_TRACE(testing::Message() << rules.name << " size " << size << " seed " << seed);
                check(params, pieces, mechapunk::FacadesOf(params, pieces, RoomOf));
                if (testing::Test::HasFailure()) {
                    return;
                }
            }
        }
    }
}

}  // namespace

TEST(FacadeKinds, EveryPaneHasOnePlace) {
    ForEachBuilding([](const KitParams&, const std::vector<KitPiece>& pieces, const Facades& facades) {
        std::vector<int> found(pieces.size(), 0);
        std::set<std::tuple<std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t>> places;
        for (const auto& pane : facades.panes) {
            ++found.at(pane.piece);
            const FacadeWall& wall = facades.walls.at(pane.wall);
            EXPECT_LT(pane.column, wall.cells);
            EXPECT_LT(pane.row, wall.endFloor - wall.firstFloor);
            EXPECT_LT(pane.number, mechapunk::kPanesPerCell);
            EXPECT_TRUE(places.emplace(pane.wall, pane.column, pane.row, pane.number).second);
        }
        for (const std::uint32_t piece : facades.roofPanes) {
            ++found.at(piece);
        }
        for (std::size_t index = 0; index < pieces.size(); ++index) {
            EXPECT_EQ(found[index], IsPane(pieces[index]) ? 1 : 0);
        }
    });
}

TEST(FacadeKinds, APaneLiesInItsCell) {
    ForEachBuilding([](const KitParams&, const std::vector<KitPiece>& pieces, const Facades& facades) {
        for (const auto& pane : facades.panes) {
            const FacadeWall& wall = facades.walls.at(pane.wall);
            const KitPiece& piece = pieces.at(pane.piece);
            const glm::vec3 center = (piece.minimum + piece.maximum) * 0.5F;
            const float length = glm::distance(wall.left, wall.right);
            const glm::vec3 right = (wall.right - wall.left) / length;
            const float column = glm::dot(center - wall.left, right) / length * static_cast<float>(wall.cells);
            // Walkway doors may share out cells unevenly; elsewhere the
            // middle of a pane is in its own cell.
            if (!wall.kind.walkway) {
                EXPECT_NEAR(column, static_cast<float>(pane.column) + 0.5F, 0.51F);
            }
            const float row = (center.y / wall.floorHeight) - static_cast<float>(wall.firstFloor);
            EXPECT_GE(row, static_cast<float>(pane.row));
            EXPECT_LE(row, static_cast<float>(pane.row) + 1.0F);
        }
    });
}

TEST(FacadeKinds, LeftAndRightAreSeenFromOutside) {
    ForEachBuilding([](const KitParams&, const std::vector<KitPiece>&, const Facades& facades) {
        EXPECT_FALSE(facades.walls.empty());
        for (const FacadeWall& wall : facades.walls) {
            const glm::vec3 right = glm::normalize(wall.right - wall.left);
            EXPECT_NEAR(glm::dot(glm::cross(glm::vec3{0.0F, 1.0F, 0.0F}, wall.outward), right), 1.0F, 1e-5F);
            EXPECT_LT(wall.firstFloor, wall.endFloor);
            EXPECT_GE(wall.cells, 1U);
        }
    });
}

// The shed's monitor roof lights stand on no outside wall. The warehouse and the
// factory have roof lights in the kit too, which it does not build today.
TEST(FacadeKinds, RoofLightsAreRoofPanes) {
    std::set<LabStyle> with;
    ForEachBuilding([&](const KitParams& params, const std::vector<KitPiece>&, const Facades& facades) {
        if (!facades.roofPanes.empty()) {
            with.insert(params.style);
        }
    });
    EXPECT_TRUE(with.contains(LabStyle::Shed));
}

TEST(FacadeKinds, TheSameBuildingGivesTheSameWalls) {
    ForEachBuilding([](const KitParams& params, const std::vector<KitPiece>& pieces, const Facades& facades) {
        const Facades again = mechapunk::FacadesOf(params, pieces, RoomOf);
        ASSERT_EQ(again.walls.size(), facades.walls.size());
        for (std::size_t index = 0; index < facades.walls.size(); ++index) {
            EXPECT_EQ(again.walls[index].kind, facades.walls[index].kind);
            EXPECT_EQ(again.walls[index].left, facades.walls[index].left);
            EXPECT_EQ(again.walls[index].cells, facades.walls[index].cells);
        }
        EXPECT_EQ(again.panes.size(), facades.panes.size());
        EXPECT_EQ(again.roofPanes, facades.roofPanes);
    });
}
