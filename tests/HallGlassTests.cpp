// REQ-319: the glass before a tall hall looks into one space.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <vector>

#include "FacadeKinds.hpp"
#include "InteriorCut.hpp"
#include "KitLook.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

namespace {

using mechapunk::HallPicture;
using mechapunk::HallView;
using mechapunk::KitParams;
using mechapunk::KitPiece;
using mechapunk::LabStyle;
using mechapunk::PieceKind;

constexpr std::array kHalls{std::pair{LabStyle::CityHall, HallPicture::CityHall}, std::pair{LabStyle::Mall, HallPicture::Mall},
                            std::pair{LabStyle::Cinema, HallPicture::Cinema}, std::pair{LabStyle::Theater, HallPicture::Theater}};

std::vector<KitPiece> HallPanes(const std::vector<KitPiece>& pieces) {
    std::vector<KitPiece> panes;
    std::ranges::copy_if(pieces, std::back_inserter(panes),
                         [](const KitPiece& piece) { return piece.hall.picture != HallPicture::None; });
    return panes;
}

bool AlongX(const KitPiece& pane) { return pane.maximum.z - pane.minimum.z < pane.maximum.x - pane.minimum.x; }

// Where the hall a pane looks into stands: its middle, its floor, its size.
void ExpectSameHall(const KitPiece& pane, const mechapunk::HallBox& hall) {
    const HallView view = mechapunk::ViewOf(pane);
    const float at = AlongX(pane) ? pane.minimum.x + pane.maximum.x : pane.minimum.z + pane.maximum.z;
    EXPECT_NEAR((at * 0.5F) - view.across, hall.middle, 1e-3F);
    EXPECT_NEAR(pane.minimum.y - view.up, hall.foot, 1e-3F);
    EXPECT_FLOAT_EQ(view.width, hall.width);
    EXPECT_FLOAT_EQ(view.height, hall.height);
}

}  // namespace

TEST(HallGlass, EveryStreetPaneOfAHallLooksIntoTheSameBox) {
    for (const auto& [style, picture] : kHalls) {
        const auto panes = HallPanes(mechapunk::GenerateBuilding(mechapunk::DefaultsOf(style)));
        std::vector<KitPiece> street;
        std::ranges::copy_if(panes, std::back_inserter(street),
                             [](const KitPiece& pane) { return AlongX(pane) && pane.outward > 0; });
        ASSERT_GE(street.size(), 2U) << mechapunk::RulesOf(style).name;
        for (const KitPiece& pane : street) {
            EXPECT_EQ(pane.hall.picture, picture);
            ExpectSameHall(pane, street.front().hall);
            // On the lot's middle, as all four halls are, and behind the pane.
            EXPECT_NEAR(pane.hall.middle, 0.0F, 0.51F);
            EXPECT_GE(pane.minimum.y, pane.hall.foot - 1e-3F);
            EXPECT_LE(pane.maximum.y, pane.hall.foot + pane.hall.height + 1e-3F);
            EXPECT_GE(pane.minimum.x, -(pane.hall.width * 0.5F) - 0.51F);
            EXPECT_LE(pane.maximum.x, (pane.hall.width * 0.5F) + 0.51F);
        }
        // Higher than a storey: the hall is one, not one a floor.
        EXPECT_GT(street.front().hall.height, mechapunk::DefaultsOf(style).floorHeight * 1.5F);
    }
}

TEST(HallGlass, DoorsAndAnOpenFloorCutThePaneButNotTheHall) {
    for (const auto& [style, picture] : kHalls) {
        KitParams params = mechapunk::DefaultsOf(style);
        const float middle = static_cast<float>(params.lotWidth) * 0.5F;
        params.streetDoors = {middle - 3.0F, middle + 3.0F};
        const auto pieces = mechapunk::GenerateBuilding(params);
        const auto cut = HallPanes(mechapunk::CutPieces(pieces, 0, params, {}));
        ASSERT_GE(cut.size(), 5U) << mechapunk::RulesOf(style).name;  // Two doors, and glass beside them.
        const auto street = std::ranges::find_if(cut, [](const KitPiece& pane) { return AlongX(pane); });
        for (const KitPiece& pane : cut) {
            if (AlongX(pane) && pane.outward > 0) {
                ExpectSameHall(pane, street->hall);
            }
        }
    }
}

// The sides of an atrium or a foyer, on the smallest and the biggest lots too.
TEST(HallGlass, SidesLookAtTheMiddleOfTheSameHallOnEveryLot) {
    for (const auto& [style, picture] : kHalls) {
        const auto& rules = mechapunk::RulesOf(style);
        for (const bool big : {false, true}) {
            KitParams params = mechapunk::DefaultsOf(style);
            params.lotWidth = big ? rules.maxWidth : rules.minWidth;
            params.lotDepth = big ? rules.maxDepth : rules.minDepth;
            params.floors = big ? rules.maxFloors : rules.minFloors;
            const auto panes = HallPanes(mechapunk::GenerateBuilding(params));
            ASSERT_FALSE(panes.empty()) << rules.name;
            // The hall stands on its glass front.
            float low = 1e9F;
            float high = -1e9F;
            float front = -1e9F;
            for (const KitPiece& pane : panes) {
                if (AlongX(pane) && pane.outward > 0) {
                    low = std::min(low, pane.minimum.x);
                    high = std::max(high, pane.maximum.x);
                    front = std::max(front, pane.maximum.z);
                }
            }
            for (const KitPiece& pane : panes) {
                EXPECT_FLOAT_EQ(pane.hall.width, panes.front().hall.width) << rules.name;
                EXPECT_FLOAT_EQ(pane.hall.height, panes.front().hall.height) << rules.name;
                EXPECT_FLOAT_EQ(pane.hall.foot, panes.front().hall.foot) << rules.name;
                if (AlongX(pane)) {
                    EXPECT_NEAR(pane.hall.middle, (low + high) * 0.5F, 0.51F) << rules.name;
                } else {
                    // Behind the front, and the pane is no further from it than the hall is deep.
                    EXPECT_LT(pane.hall.middle, front) << rules.name;
                    EXPECT_NEAR(pane.hall.middle, (pane.minimum.z + pane.maximum.z) * 0.5F,
                                (pane.maximum.z - pane.minimum.z) + 0.51F)
                        << rules.name;
                }
            }
        }
    }
}

// Whether a window is lit hangs on its number: the wide panes of a hall take
// as many numbers as the small ones they stand for.
TEST(HallGlass, AHallLeavesTheOtherWindowsTheirNumbers) {
    const KitParams params = mechapunk::DefaultsOf(LabStyle::CityHall);
    const auto pieces = mechapunk::GenerateBuilding(params);
    for (std::size_t index = 0; index + 1 < pieces.size(); ++index) {
        if (pieces[index].hall.picture == HallPicture::None) {
            continue;
        }
        const float length = std::max(pieces[index].maximum.x - pieces[index].minimum.x,
                                      pieces[index].maximum.z - pieces[index].minimum.z);
        const auto next = std::find_if(pieces.begin() + static_cast<std::ptrdiff_t>(index) + 1, pieces.end(),
                                       [](const KitPiece& piece) { return piece.kind == PieceKind::Glass; });
        ASSERT_NE(next, pieces.end());
        EXPECT_EQ(next->index - pieces[index].index, static_cast<std::uint32_t>(std::lround(length / params.mullionSpacing)));
    }
}

TEST(HallGlass, OtherWindowsKeepTheirRooms) {
    for (int index = 0; index < mechapunk::kLabStyles; ++index) {
        const auto style = static_cast<LabStyle>(index);
        const bool tall = std::ranges::any_of(kHalls, [style](const auto& hall) { return hall.first == style; });
        const auto pieces = mechapunk::GenerateBuilding(mechapunk::DefaultsOf(style));
        EXPECT_EQ(!HallPanes(pieces).empty(), tall) << mechapunk::RulesOf(style).name;
        for (const KitPiece& pane : HallPanes(pieces)) {
            EXPECT_EQ(pane.kind, PieceKind::Glass);
            // City Hall's towers keep their offices.
            EXPECT_LT(pane.floor, 5U);
        }
    }
}

// FR-005: from the floor to the ceiling on both floors, end to end.
TEST(HallGlass, TheTheaterHasGlassBetweenItsColumns) {
    const KitParams params = mechapunk::DefaultsOf(LabStyle::Theater);
    const auto panes = HallPanes(mechapunk::GenerateBuilding(params));
    for (const std::uint32_t floor : {0U, 1U}) {
        float glass = 0.0F;
        for (const KitPiece& pane : panes) {
            if (pane.floor == floor && AlongX(pane) && pane.outward > 0) {
                glass += pane.maximum.x - pane.minimum.x;
                EXPECT_NEAR(pane.maximum.y - pane.minimum.y, params.floorHeight - params.slabThickness, 1e-3F);
            }
        }
        EXPECT_NEAR(glass, static_cast<float>(params.lotWidth), 0.01F);
    }
}

// No row of offices stands between the glass and the canopy: the hall behind
// is higher than both.
TEST(HallGlass, CityHallsEntranceIsGlassUpToTheCanopy) {
    const auto pieces = mechapunk::GenerateBuilding(mechapunk::DefaultsOf(LabStyle::CityHall));
    const auto panes = HallPanes(pieces);
    ASSERT_FALSE(panes.empty());
    std::set<std::uint32_t> floors;
    for (const KitPiece& pane : panes) {
        floors.insert(pane.floor);
    }
    EXPECT_EQ(floors, (std::set<std::uint32_t>{0, 1, 2}));
    const KitPiece& hall = panes.front();
    for (const KitPiece& piece : pieces) {
        if (piece.kind == PieceKind::Glass && piece.hall.picture == HallPicture::None && AlongX(piece) &&
            piece.minimum.z > hall.minimum.z - 1.0F && piece.floor < 4) {
            EXPECT_TRUE(piece.maximum.x <= -hall.hall.width * 0.5F || piece.minimum.x >= hall.hall.width * 0.5F)
                << "a room before the hall on floor " << piece.floor;
        }
    }
}

// Each material is a draw of its own: few a building.
TEST(HallGlass, AHallIsSeenThroughFewMaterials) {
    for (const auto& [style, picture] : kHalls) {
        std::set<std::array<long, 4>> views;
        for (const KitPiece& pane : HallPanes(mechapunk::GenerateBuilding(mechapunk::DefaultsOf(style)))) {
            const HallView view = mechapunk::ViewOf(pane);
            views.insert({std::lround(view.across * 100.0F), std::lround(view.up * 100.0F), AlongX(pane) ? 1 : 0, pane.outward});
        }
        EXPECT_LE(views.size(), 12U) << mechapunk::RulesOf(style).name;
    }
}

TEST(HallGlass, HallsAreLitAndHaveAMiddleBay) {
    const auto panes = HallPanes(mechapunk::GenerateBuilding(mechapunk::DefaultsOf(LabStyle::Cinema)));
    for (const auto& draw : mechapunk::LookOf(panes, 3, {})) {
        EXPECT_NE(draw.glow, glm::vec3(0.0F));
        EXPECT_EQ(draw.hall.picture, HallPicture::Cinema);
    }
    for (float width = 8.0F; width < 60.0F; width += 0.7F) {
        for (const auto& [style, picture] : kHalls) {
            const int bays = mechapunk::HallBaysOf(picture, width);
            EXPECT_EQ(bays % 2, 1);
            if (width >= 24.0F) {
                const float bay = width / static_cast<float>(bays) / mechapunk::ShapeOf(picture).bay;
                EXPECT_GT(bay, 0.6F);
                EXPECT_LT(bay, 2.01F);
            }
        }
    }
}

// Far away the panes stand by themselves, not in the wall's picture.
TEST(HallGlass, FarWallsLeaveHallsToTheirOwnPanes) {
    for (const auto& [style, picture] : kHalls) {
        const KitParams params = mechapunk::DefaultsOf(style);
        const auto pieces = mechapunk::GenerateBuilding(params);
        const auto facades = mechapunk::FacadesOf(params, pieces, [](std::uint32_t) { return mechapunk::WindowRoom::Home; });
        for (std::uint32_t index = 0; index < pieces.size(); ++index) {
            if (pieces[index].hall.picture != HallPicture::None) {
                EXPECT_TRUE(std::ranges::binary_search(facades.loosePanes, index));
            }
        }
    }
}
