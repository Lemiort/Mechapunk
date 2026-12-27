// What each style's outside is made of, and the posters its signs wear.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

#include "BuildingKit.hpp"
#include "KitLook.hpp"
#include "SignAds.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"

using mechapunk::FacadeKit;
using mechapunk::GenerateBuilding;
using mechapunk::KitParams;
using mechapunk::KitPiece;
using mechapunk::LabStyle;
using mechapunk::Ornament;
using mechapunk::PieceKind;

namespace {

std::ptrdiff_t CountOf(const std::vector<KitPiece>& pieces, PieceKind kind) {
    return std::ranges::count(pieces, kind, &KitPiece::kind);
}

// A plain office block of 30 x 20 m walled in "kit", nothing hung on it.
KitParams Walled(FacadeKit kit) {
    KitParams params = mechapunk::DefaultsOf(LabStyle::OfficeTower);
    params.lotWidth = 30;
    params.lotDepth = 24;
    params.floors = 8;
    params.kitFromStyle = false;
    params.kit = kit;
    params.interiors = false;
    params.ornaments = false;
    params.neon = false;
    params.clutter = 0.0F;
    return params;
}

// The panes of the street face on one middle floor, as widths and heights.
struct Pane {
    float width{};
    float height{};
};
std::vector<Pane> StreetPanes(const std::vector<KitPiece>& pieces, std::uint32_t floor) {
    float front = -1000.0F;
    const auto isPane = [&](const KitPiece& piece) {
        return piece.floor == floor &&
               (piece.kind == PieceKind::Glass || piece.kind == PieceKind::Panorama) &&
               piece.maximum.x - piece.minimum.x > piece.maximum.z - piece.minimum.z;
    };
    for (const KitPiece& piece : pieces) {
        if (isPane(piece)) {
            front = std::max(front, piece.maximum.z);
        }
    }
    std::vector<Pane> panes;
    for (const KitPiece& piece : pieces) {
        if (isPane(piece) && piece.maximum.z > front - 1.0F) {
            panes.push_back({.width = piece.maximum.x - piece.minimum.x,
                             .height = piece.maximum.y - piece.minimum.y});
        }
    }
    return panes;
}

// Every style at its smallest and its biggest, for a few seeds.
template <typename Check>
void ForEachBuilding(const Check& check) {
    for (int index = 0; index < mechapunk::kLabStyles; ++index) {
        const auto style = static_cast<LabStyle>(index);
        const mechapunk::StyleRules& rules = mechapunk::RulesOf(style);
        for (const bool big : {false, true}) {
            for (const std::uint64_t seed : {1ULL, 2ULL, 3ULL, 11ULL}) {
                KitParams params = mechapunk::DefaultsOf(style);
                params.lotWidth = big ? rules.maxWidth : rules.minWidth;
                params.lotDepth = big ? rules.maxDepth : rules.minDepth;
                params.floors = big ? rules.maxFloors : rules.minFloors;
                params.seed = seed;
                // The outside alone: a cinema's screen and a food court's
                // menu boards are lit pieces of their rooms, not signs.
                params.interiors = false;
                SCOPED_TRACE(testing::Message() << rules.name << " seed " << seed);
                check(params, GenerateBuilding(params));
            }
        }
    }
}

}  // namespace

// Each kind of wall reads as itself: glass from slab to slab on curtain walls,
// with fins off it where asked, a low band on a ribbon, separate windows on a
// punched wall, blades and no window on louvres.
// REQ-097
TEST(FacadeRules, EveryKindOfWallHasItsOwnOpenings) {
    const std::uint32_t floor = 3;
    const auto curtain = GenerateBuilding(Walled(FacadeKit::Curtain));
    const auto fins = GenerateBuilding(Walled(FacadeKit::Fins));
    const auto ribbon = GenerateBuilding(Walled(FacadeKit::Ribbon));
    const auto punched = GenerateBuilding(Walled(FacadeKit::Punched));
    const auto louvres = GenerateBuilding(Walled(FacadeKit::Louvres));

    const auto heightOf = [&](const std::vector<KitPiece>& pieces) {
        float height = 0.0F;
        for (const Pane& pane : StreetPanes(pieces, floor)) {
            height = std::max(height, pane.height);
        }
        return height;
    };
    const auto glassOf = [&](const std::vector<KitPiece>& pieces) {
        float width = 0.0F;
        for (const Pane& pane : StreetPanes(pieces, floor)) {
            width += pane.width;
        }
        return width;
    };
    ASSERT_FALSE(StreetPanes(curtain, floor).empty());
    ASSERT_FALSE(StreetPanes(ribbon, floor).empty());
    ASSERT_FALSE(StreetPanes(punched, floor).empty());
    EXPECT_GT(heightOf(curtain), heightOf(ribbon) + 0.5F);
    EXPECT_GT(glassOf(ribbon), glassOf(punched) * 1.3F) << "a band of glass, not windows";
    EXPECT_GT(CountOf(fins, PieceKind::Fin), CountOf(curtain, PieceKind::Fin));
    EXPECT_GT(CountOf(louvres, PieceKind::Louvre), 0);
    EXPECT_TRUE(StreetPanes(louvres, floor).empty());
    EXPECT_EQ(CountOf(curtain, PieceKind::Louvre), 0);
}

// The roofs: a parapet on every block, a machine room over it, steps on a
// crown, terraces on a terraced block, and glass in a workshop's roof lights
// and a factory's saw teeth.
// REQ-097
TEST(FacadeRules, EveryRoofHasItsOwnPieces) {
    const auto roofOf = [](const KitParams& given) {
        return static_cast<float>(mechapunk::Clamped(given).floors) *
               mechapunk::Clamped(given).floorHeight;
    };
    for (const LabStyle style : {LabStyle::Slab, LabStyle::Setback, LabStyle::OfficeTower,
                                 LabStyle::PointTower, LabStyle::Hospital}) {
        const KitParams params = mechapunk::DefaultsOf(style);
        const auto pieces = GenerateBuilding(params);
        const char* name = mechapunk::RulesOf(style).name;
        EXPECT_GT(CountOf(pieces, PieceKind::Parapet), 0) << name;
        EXPECT_TRUE(std::ranges::any_of(pieces, [&](const KitPiece& piece) {
            return piece.kind == PieceKind::Roof && piece.minimum.y > roofOf(params) - 0.5F;
        })) << name << " has no machine room";
    }
    for (const LabStyle style : {LabStyle::Shed, LabStyle::Factory}) {
        const KitParams params = mechapunk::DefaultsOf(style);
        const auto pieces = GenerateBuilding(params);
        const auto masses = mechapunk::MassingOf(mechapunk::Clamped(params));
        const auto hallMass =
            std::ranges::find(masses, mechapunk::MassKind::Hall, &mechapunk::Mass::kind);
        ASSERT_NE(hallMass, masses.end()) << mechapunk::RulesOf(style).name;
        const float hall =
            static_cast<float>(hallMass->endFloor) * mechapunk::Clamped(params).floorHeight;
        EXPECT_TRUE(std::ranges::any_of(pieces, [&](const KitPiece& piece) {
            return piece.kind == PieceKind::Glass && piece.maximum.y > hall;
        })) << mechapunk::RulesOf(style).name << " has no roof lights";
    }
    KitParams crowned = mechapunk::DefaultsOf(LabStyle::Slab);
    crowned.crownSteps = 0;
    const std::size_t plain = mechapunk::MassingOf(mechapunk::Clamped(crowned)).size();
    crowned.crownSteps = 2;
    EXPECT_EQ(mechapunk::MassingOf(mechapunk::Clamped(crowned)).size(), plain + 2);
    EXPECT_GT(mechapunk::MassingOf(mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::Terraced))).size(), 1U);
}

// The window rhythm is the style's bay, a wider bay making fewer windows;
// what stands on a roof is placed by the building's seed, the same every time
// and not the same on every building.
// REQ-039
TEST(FacadeRules, WindowsFollowTheBayAndRoofGearFollowsTheSeed) {
    KitParams narrow = Walled(FacadeKit::Punched);
    narrow.bayWidth = 3.0F;
    KitParams wide = narrow;
    wide.bayWidth = 6.0F;
    const std::size_t many = StreetPanes(GenerateBuilding(narrow), 3).size();
    const std::size_t few = StreetPanes(GenerateBuilding(wide), 3).size();
    EXPECT_GT(few, 0U);
    EXPECT_NEAR(static_cast<double>(many) / static_cast<double>(few), 2.0, 0.35);

    const auto gearOf = [](std::uint64_t seed) {
        KitParams params = mechapunk::DefaultsOf(LabStyle::Slab);
        params.seed = seed;
        const float roof = static_cast<float>(mechapunk::Clamped(params).floors) *
                           mechapunk::Clamped(params).floorHeight;
        std::vector<std::array<float, 3>> gear;
        for (const KitPiece& piece : GenerateBuilding(params)) {
            if (piece.kind == PieceKind::Roof && piece.minimum.y > roof - 0.5F) {
                gear.push_back({piece.minimum.x, piece.minimum.z, piece.maximum.y});
            }
        }
        return gear;
    };
    EXPECT_GT(gearOf(1).size(), 2U);
    EXPECT_EQ(gearOf(1), gearOf(1));
    EXPECT_NE(gearOf(1), gearOf(2));
}

// Which windows are lit is fixed by the building, the floor and the pane: the
// thousandth each of these panes falls on, worked out apart from the game.
// REQ-039
TEST(FacadeRules, TheLitWindowsKeepTheirSeeding) {
    struct Pane {
        std::uint64_t seed;
        std::uint32_t floor;
        std::uint32_t index;
        int thousandth;
    };
    for (const Pane& pane : {Pane{11, 0, 0, 195},
                            Pane{11, 3, 7, 429},
                            Pane{12, 3, 7, 271},
                            Pane{11, 4, 7, 117},
                            Pane{11, 3, 8, 787}}) {
        const auto share = static_cast<float>(pane.thousandth);
        EXPECT_TRUE(mechapunk::WindowLit(pane.seed, pane.floor, pane.index, (share + 0.5F) / 1000.0F));
        EXPECT_FALSE(mechapunk::WindowLit(pane.seed, pane.floor, pane.index, (share - 0.5F) / 1000.0F));
    }
}

// Every lit sign outside wears a poster, on every style; only the hospital's cross is
// a plain light.
// REQ-213
// REQ-216
TEST(FacadeRules, EverySignWearsAPosterButTheHospitalsCross) {
    std::size_t posters = 0;
    ForEachBuilding([&](const KitParams& params, const std::vector<KitPiece>& pieces) {
        std::vector<const KitPiece*> plain;
        for (const KitPiece& piece : pieces) {
            if (piece.kind != PieceKind::Sign) {
                EXPECT_EQ(piece.ad, -1);
                continue;
            }
            EXPECT_LT(piece.ad, mechapunk::kSignAds);
            if (piece.ad < 0) {
                plain.push_back(&piece);
            } else {
                ++posters;
            }
        }
        if (params.style != LabStyle::Hospital) {
            EXPECT_TRUE(plain.empty());
            return;
        }
        // The cross: an upright bar and a level one about one middle.
        ASSERT_EQ(plain.size(), 2U);
        const glm::vec3 a = plain[0]->maximum - plain[0]->minimum;
        const glm::vec3 b = plain[1]->maximum - plain[1]->minimum;
        EXPECT_NE(a.y > std::max(a.x, a.z), b.y > std::max(b.x, b.z));
        EXPECT_NEAR(plain[0]->minimum.y + plain[0]->maximum.y,
                    plain[1]->minimum.y + plain[1]->maximum.y, 0.1F);
    });
    EXPECT_GT(posters, 0U);
}

// A poster's shape follows the sign's face and its picture the building's seed
// and the sign's number: the same every time, and every picture turns up.
// REQ-215
TEST(FacadeRules, ASignsPosterIsFixedByItsFaceAndItsBuilding) {
    const glm::vec3 corner{0.0F};
    const auto shapeOf = [&](float width, float height) {
        return mechapunk::SignAd(7, 0, corner, {width, height, 0.1F}) % 4;
    };
    EXPECT_EQ(shapeOf(0.5F, 5.0F), 0) << "a blade";
    EXPECT_EQ(shapeOf(3.0F, 3.0F), 1) << "a panel";
    EXPECT_EQ(shapeOf(6.0F, 2.4F), 2) << "a board";
    EXPECT_EQ(shapeOf(12.0F, 1.0F), 3) << "a band";
    std::set<int> pictures;
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        const int ad = mechapunk::SignAd(seed, 0, corner, {3.0F, 3.0F, 0.1F});
        EXPECT_EQ(ad, mechapunk::SignAd(seed, 0, {3.0F, 3.0F, 0.1F}, corner));
        pictures.insert(ad / 4);
    }
    EXPECT_EQ(pictures.size(), 4U);
    ForEachBuilding([](const KitParams& params, const std::vector<KitPiece>& pieces) {
        const auto again = GenerateBuilding(params);
        ASSERT_EQ(again.size(), pieces.size());
        for (std::size_t index = 0; index < pieces.size(); ++index) {
            EXPECT_EQ(again[index].ad, pieces[index].ad);
        }
    });
}
