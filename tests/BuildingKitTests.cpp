// The building lab's generator (BuildingKit.hpp): every style, kit and plate
// gives whole pieces inside the footprint, glass in every storey, and a
// roof on top.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>

#include "BuildingKit.hpp"

namespace sim = mechapunk::sim;
using mechapunk::FacadeKit;
using mechapunk::KitParams;
using mechapunk::PieceKind;

TEST(BuildingKit, EveryStyleAndKitBuildsWholePieces) {
    for (int style = 0; style <= static_cast<int>(sim::BuildingStyle::Shed); ++style) {
        for (int kit = 0; kit < mechapunk::kFacadeKits; ++kit) {
            for (const std::uint32_t floors : {1U, 6U, 20U, 40U}) {
                KitParams params;
                params.style = static_cast<sim::BuildingStyle>(style);
                params.kitFromStyle = false;
                params.kit = static_cast<FacadeKit>(kit);
                params.floors = floors;
                const auto pieces = mechapunk::GenerateBuilding(params);
                ASSERT_FALSE(pieces.empty());
                std::uint32_t glass = 0;
                float top = 0.0F;
                for (const auto& piece : pieces) {
                    EXPECT_LT(piece.minimum.x, piece.maximum.x);
                    EXPECT_LT(piece.minimum.y, piece.maximum.y);
                    EXPECT_LT(piece.minimum.z, piece.maximum.z);
                    EXPECT_LT(piece.floor, floors);
                    // Decks and fins stand out of the footprint by less than 2 m.
                    EXPECT_GE(piece.minimum.x, -15.0F);
                    EXPECT_LE(piece.maximum.x, 15.0F);
                    EXPECT_GE(piece.minimum.z, -13.0F);
                    EXPECT_LE(piece.maximum.z, 13.0F);
                    glass += piece.kind == PieceKind::Glass ? 1U : 0U;
                    top = std::max(top, piece.maximum.y);
                }
                EXPECT_GT(glass, floors) << style << " " << kit;
                EXPECT_GT(top, static_cast<float>(floors) * params.floorHeight);
            }
        }
    }
}

TEST(BuildingKit, AnOwnPlateShapesTheUpperFloors) {
    KitParams params;
    params.customPlate = true;
    params.core = sim::CorePlace::Middle;
    params.bays[0] = 3;
    params.bays[1] = 0;
    params.bays[2] = 0;
    params.bays[3] = 3;
    params.floors = 5;
    const auto pieces = mechapunk::GenerateBuilding(params);
    // Upper floors stop short on the east back and the west front.
    const bool eastBack = std::ranges::any_of(pieces, [](const mechapunk::KitPiece& piece) {
        return piece.floor >= 1 && piece.kind == PieceKind::Wall && piece.minimum.x > 3.0F &&
               piece.maximum.z < -2.0F;
    });
    EXPECT_FALSE(eastBack);
}
