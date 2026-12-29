// REQ-288
// The windows of simple buildings (WindowMap.hpp, SimpleBuilding.hpp).

#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "InteriorWindows.hpp"
#include "SimpleBuilding.hpp"

using namespace mechapunk;

namespace {

struct Lit {
    KitParams params;
    std::vector<KitPiece> pieces;
    Facades facades;
    SimpleForm form;
};

Lit MakeLit(LabStyle style, std::uint64_t seed, const Placement& placement) {
    KitParams params = DefaultsOf(style);
    params.seed = seed;
    params.interiors = false;
    Lit made{.params = Clamped(params)};
    made.pieces = GenerateBuilding(made.params);
    made.facades = FacadesOf(made.params, made.pieces, [](std::uint32_t floor) { return floor == 0 ? WindowRoom::Leisure : WindowRoom::Home; });
    std::set<FacadeKind> kinds;
    for (const FacadeWall& wall : made.facades.walls) {
        if (NeedsTile(wall.kind)) {
            kinds.insert(TileKindOf(wall.kind));
        }
    }
    TileCatalogue tiles;
    for (const FacadeKind& kind : kinds) {
        tiles.tiles.push_back({.kind = kind});
    }
    made.form = MakeSimpleForm(made.params, made.pieces, made.facades, tiles, {}).value();
    LightWindows(made.form, made.params, made.pieces, made.facades, placement);
    return made;
}

}  // namespace

// REQ-118
TEST(WindowMap, TheSameWindowsAreLit) {
    for (int index = 0; index < kLabStyles; ++index) {
        const auto style = static_cast<LabStyle>(index);
        SCOPED_TRACE(RulesOf(style).name);
        const Lit made = MakeLit(style, 11, {.center = {12.0F, 0.0F, -7.0F}, .facing = 1, .unitsPerMeter = 0.05F});
        std::map<std::uint32_t, const SimpleWall*> walls;
        for (const SimpleWall& wall : made.form.walls) {
            walls[wall.facade] = &wall;
        }
        std::set<std::pair<std::size_t, std::uint32_t>> used;
        for (const WallPane& pane : made.facades.panes) {
            const auto wall = walls.find(pane.wall);
            if (wall == walls.end()) {
                continue;  // An open deck or a walkway, drawn by its pieces.
            }
            ASSERT_LT(pane.column, wall->second->wall.cells);
            const std::size_t cell = wall->second->firstCell + (pane.row * wall->second->wall.cells) + pane.column;
            ASSERT_LT(cell, made.form.windows.size());
            // No two panes share a place.
            EXPECT_TRUE(used.emplace(cell, pane.number).second);
            const KitPiece& piece = made.pieces[pane.piece];
            EXPECT_EQ(made.form.windows[cell].light.at(pane.number) != 0, WindowLit(made.params.seed, piece.floor, piece.index));
        }
        // Nothing shines where no pane is.
        for (std::size_t cell = 0; cell < made.form.windows.size(); ++cell) {
            for (std::uint32_t number = 0; number < kPanesPerCell; ++number) {
                if (!used.contains({cell, number})) {
                    EXPECT_EQ(made.form.windows[cell].light.at(number), 0);
                }
            }
        }
        ASSERT_EQ(made.form.loosePanes.size(), made.facades.loosePanes.size());
        for (std::size_t loose = 0; loose < made.form.loosePanes.size(); ++loose) {
            const KitPiece& piece = made.pieces[made.facades.loosePanes[loose]];
            // Tall halls are always lit. REQ-319
            EXPECT_EQ(made.form.loosePanes[loose].glow != glm::vec3{0.0F},
                      piece.hall.picture != HallPicture::None || WindowLit(made.params.seed, piece.floor, piece.index));
        }
    }
}

// The hash itself: another building, floor or window is another draw, and
// the numbers never change, so a city keeps its lights.
// REQ-118
TEST(WindowMap, AWindowsLightIsAHashOfItsPlace) {
    const auto draw = [](std::uint64_t seed, std::uint32_t floor, std::uint32_t index) {
        for (int share = 0; share <= 1000; ++share) {
            if (WindowLit(seed, floor, index, (static_cast<float>(share) + 0.5F) / 1000.0F)) {
                return share;
            }
        }
        return -1;
    };
    EXPECT_EQ(draw(11, 0, 0), 195);
    EXPECT_EQ(draw(11, 3, 7), 429);
    EXPECT_EQ(draw(12, 3, 7), 271);
    EXPECT_EQ(draw(11, 4, 7), 117);
    EXPECT_EQ(draw(11, 3, 8), 787);
}

TEST(WindowMap, RoomsGoByThePlaceInTheWorld) {
    const Placement here{.unitsPerMeter = 0.05F};
    const Lit one = MakeLit(LabStyle::Slab, 5, here);
    EXPECT_EQ(one.form.windows, MakeLit(LabStyle::Slab, 5, here).form.windows);
    const Lit other = MakeLit(LabStyle::Slab, 5, {.center = {3.0F, 0.0F, 0.0F}, .unitsPerMeter = 0.05F});
    EXPECT_NE(one.form.windows, other.form.windows);
}

TEST(WindowMap, PlacesNeverOverlap) {
    CellPlaces places;
    std::map<std::uint32_t, std::uint32_t> taken;
    std::uint32_t dice = 1;
    for (int step = 0; step < 2000; ++step) {
        dice = (dice * 1664525U) + 1013904223U;
        if ((dice >> 28U) < 9U || taken.empty()) {
            const std::uint32_t count = 1 + ((dice >> 8U) % 300U);
            const std::uint32_t first = places.Take(count);
            const auto next = taken.lower_bound(first);
            ASSERT_TRUE(next == taken.end() || first + count <= next->first);
            ASSERT_TRUE(next == taken.begin() || std::prev(next)->first + std::prev(next)->second <= first);
            ASSERT_LE(first + count, places.End());
            taken[first] = count;
        } else {
            auto gone = taken.begin();
            std::advance(gone, (dice >> 8U) % taken.size());
            places.Give(gone->first, gone->second);
            taken.erase(gone);
        }
    }
    for (const auto& [first, count] : taken) {
        places.Give(first, count);
    }
    EXPECT_EQ(places.End(), 0U);
}

TEST(WindowMap, ADemolishedBuildingsPlaceIsUsedAgain) {
    CellPlaces places;
    const std::uint32_t first = places.Take(100);
    const std::uint32_t second = places.Take(50);
    const std::uint32_t third = places.Take(10);
    places.Give(second, 50);
    EXPECT_EQ(places.Take(30), second);
    EXPECT_EQ(places.Take(20), second + 30);
    EXPECT_EQ(places.Take(5), third + 10);
    places.Give(first, 100);
    EXPECT_EQ(places.Take(0), 0U);
}
