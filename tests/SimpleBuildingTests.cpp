// REQ-288
// The simple form of a building (SimpleBuilding.hpp), over every style.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <set>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include "SimpleBuilding.hpp"

using namespace mechapunk;

namespace {

// Every kind of wall the building has, with a tile.
TileCatalogue TilesFor(const Facades& facades) {
    std::set<FacadeKind> kinds;
    for (const FacadeWall& wall : facades.walls) {
        if (NeedsTile(wall.kind)) {
            kinds.insert(TileKindOf(wall.kind));
        }
    }
    TileCatalogue tiles;
    for (const FacadeKind& kind : kinds) {
        tiles.tiles.push_back({.kind = kind});
    }
    return tiles;
}

struct Made {
    KitParams params;
    std::vector<KitPiece> pieces;
    Facades facades;
    SimpleForm form;
};

void ForEachStyle(const std::function<void(const Made&)>& check) {
    for (int index = 0; index < kLabStyles; ++index) {
        const auto style = static_cast<LabStyle>(index);
        for (const std::uint64_t seed : {3U, 11U}) {
            KitParams params = DefaultsOf(style);
            params.interiors = false;
            params.seed = seed;
            Made made{.params = Clamped(params)};
            made.pieces = GenerateBuilding(made.params);
            made.facades = FacadesOf(made.params, made.pieces, [](std::uint32_t) { return WindowRoom::Office; });
            const auto form = MakeSimpleForm(made.params, made.pieces, made.facades, TilesFor(made.facades), {});
            SCOPED_TRACE(testing::Message() << RulesOf(style).name << " seed " << seed);
            ASSERT_TRUE(form.has_value());
            made.form = *form;
            check(made);
        }
    }
}

}  // namespace

TEST(SimpleBuilding, KeepsTheOutlineOfEveryBlock) {
    ForEachStyle([](const Made& made) {
        const KitParams& params = made.params;
        const std::vector<Mass> masses = MassingOf(params);
        const glm::vec3 middle{static_cast<float>(params.lotWidth) * 0.5F, 0.0F, static_cast<float>(params.lotDepth) * 0.5F};
        // A roof on each, first of the boxes.
        ASSERT_GE(made.form.boxes.size(), masses.size());
        for (std::size_t index = 0; index < masses.size(); ++index) {
            const Mass& mass = masses[index];
            const Transform& roof = made.form.boxes[index].transform;
            EXPECT_FLOAT_EQ(roof.position.y, static_cast<float>(mass.endFloor) * params.floorHeight);
            EXPECT_FLOAT_EQ(roof.position.x + middle.x - (roof.scale.x * 0.5F), static_cast<float>(mass.x0));
            EXPECT_FLOAT_EQ(roof.position.z + middle.z + (roof.scale.z * 0.5F), static_cast<float>(mass.z1));
        }
        // On every floor the walls go round the blocks: as long as their outline.
        std::uint32_t floors = 0;
        for (const Mass& mass : masses) {
            floors = std::max(floors, mass.endFloor);
        }
        for (std::uint32_t floor = 0; floor < floors; ++floor) {
            const auto inside = [&](int x, int z) {
                return std::ranges::any_of(masses, [&](const Mass& mass) {
                    return x >= mass.x0 && x < mass.x1 && z >= mass.z0 && z < mass.z1 && floor >= mass.firstFloor && floor < mass.endFloor;
                });
            };
            int outline = 0;
            for (int x = -1; x <= params.lotWidth; ++x) {
                for (int z = -1; z <= params.lotDepth; ++z) {
                    outline += (inside(x, z) != inside(x + 1, z) ? 1 : 0) + (inside(x, z) != inside(x, z + 1) ? 1 : 0);
                }
            }
            float walls = 0.0F;
            for (const FacadeWall& wall : made.facades.walls) {
                walls += floor >= wall.firstFloor && floor < wall.endFloor ? glm::distance(wall.left, wall.right) : 0.0F;
            }
            EXPECT_NEAR(walls, static_cast<float>(outline), 0.01F) << "floor " << floor;
        }
        EXPECT_EQ(std::ssize(made.form.walls), std::ranges::count_if(made.facades.walls, [](const FacadeWall& wall) { return NeedsTile(wall.kind); }));
    });
}

TEST(SimpleBuilding, KeepsNeonAndSigns) {
    ForEachStyle([](const Made& made) {
        std::vector<KitPiece> shining;
        for (const KitPiece& piece : made.pieces) {
            if (piece.kind == PieceKind::Neon || piece.kind == PieceKind::Sign || piece.kind == PieceKind::Beacon) {
                shining.push_back(piece);
            }
        }
        for (const KitDraw& draw : LookOf(shining, made.params.seed, {})) {
            if (draw.glow == glm::vec3{0.0F} && draw.ad < 0) {
                continue;
            }
            EXPECT_TRUE(std::ranges::any_of(made.form.lights, [&](const KitDraw& light) {
                return light.transform.position == draw.transform.position && light.transform.scale == draw.transform.scale &&
                       light.color == draw.color && light.glow == draw.glow && light.ad == draw.ad;
            }));
        }
    });
}

// Roof lights, and the doors and windows of walkways.
TEST(SimpleBuilding, KeepsPanesWithoutATile) {
    std::set<LabStyle> with;
    ForEachStyle([&](const Made& made) {
        EXPECT_EQ(made.form.loosePanes.size(), made.facades.loosePanes.size());
        if (!made.form.loosePanes.empty()) {
            with.insert(made.params.style);
        }
    });
    EXPECT_TRUE(with.contains(LabStyle::Shed));
    EXPECT_TRUE(with.contains(LabStyle::Gallery));
}

TEST(SimpleBuilding, IsMadeTheSameAgain) {
    ForEachStyle([](const Made& made) {
        const auto again = MakeSimpleForm(made.params, made.pieces, made.facades, TilesFor(made.facades), {});
        ASSERT_TRUE(again.has_value());
        ASSERT_EQ(again->walls.size(), made.form.walls.size());
        for (std::size_t index = 0; index < again->walls.size(); ++index) {
            EXPECT_EQ(again->walls[index].tile, made.form.walls[index].tile);
            EXPECT_EQ(again->walls[index].wall.left, made.form.walls[index].wall.left);
        }
        ASSERT_EQ(again->boxes.size(), made.form.boxes.size());
        for (std::size_t index = 0; index < again->boxes.size(); ++index) {
            EXPECT_EQ(again->boxes[index].transform.position, made.form.boxes[index].transform.position);
        }
        EXPECT_EQ(again->lights.size(), made.form.lights.size());
    });
}

TEST(SimpleBuilding, NeedsATileForEveryWall) {
    ForEachStyle([](const Made& made) {
        TileCatalogue tiles = TilesFor(made.facades);
        tiles.tiles.pop_back();
        EXPECT_FALSE(MakeSimpleForm(made.params, made.pieces, made.facades, tiles, {}).has_value());
    });
}
