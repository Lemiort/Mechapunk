// Panorama panes that turn an outside corner (KitCorners.cpp): the room
// behind them ends in the next wall's glazing (InteriorWindows.hpp).

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "BuildingKit.hpp"

using mechapunk::KitParams;
using mechapunk::LabStyle;
using mechapunk::PieceKind;

// Panorama glass turns the outside corners of its floor: a pane whose end is
// flagged a corner (where the room behind it ends in glazing) meets a
// flagged pane of the other wall there, and a plain office floor has all
// four of its corners so.
TEST(BuildingKit, PanoramaPanesKnowTheCornersTheyTurn) {
    for (const LabStyle style : {LabStyle::OfficeTower, LabStyle::Skyscraper}) {
        const KitParams params = mechapunk::Clamped(mechapunk::DefaultsOf(style));
        const auto pieces = mechapunk::GenerateBuilding(params);
        struct End {
            float x, z;
            bool alongX;
            std::uint32_t floor;
            float centreX, centreZ;  // The pane's middle.
            int outward;
        };
        std::vector<End> ends;
        for (const auto& piece : pieces) {
            if (piece.kind != PieceKind::Panorama) {
                EXPECT_FALSE(piece.cornerLow || piece.cornerHigh);
                continue;
            }
            const bool alongX = piece.maximum.x - piece.minimum.x > piece.maximum.z - piece.minimum.z;
            const float x = (piece.minimum.x + piece.maximum.x) * 0.5F;
            const float z = (piece.minimum.z + piece.maximum.z) * 0.5F;
            if (piece.cornerLow) {
                ends.push_back({alongX ? piece.minimum.x : x, alongX ? z : piece.minimum.z, alongX, piece.floor, x, z, piece.outward});
            }
            if (piece.cornerHigh) {
                ends.push_back({alongX ? piece.maximum.x : x, alongX ? z : piece.maximum.z, alongX, piece.floor, x, z, piece.outward});
            }
        }
        ASSERT_FALSE(ends.empty()) << mechapunk::RulesOf(style).name;
        for (const End& end : ends) {
            const auto partner = [&](const End& other) {
                return other.floor == end.floor && other.alongX != end.alongX && std::abs(other.x - end.x) < 0.15F &&
                       std::abs(other.z - end.z) < 0.15F;
            };
            EXPECT_EQ(std::ranges::count_if(ends, partner), 1)
                << mechapunk::RulesOf(style).name << " floor " << end.floor << " at " << end.x << ", " << end.z;
            // Each faces out, away from the other wall's pane, whose glass the
            // shader leaves clear from inside.
            const auto other = std::ranges::find_if(ends, partner);
            if (other != ends.end()) {
                const float inward = end.alongX ? other->centreZ - end.centreZ : other->centreX - end.centreX;
                EXPECT_LT(inward * static_cast<float>(end.outward), 0.0F)
                    << mechapunk::RulesOf(style).name << " floor " << end.floor << " at " << end.x << ", " << end.z;
            }
        }
        // The skyscraper's first tower floor is a plain rectangle of panorama
        // glass: four corners, two ends each.
        if (style == LabStyle::Skyscraper) {
            EXPECT_EQ(std::ranges::count(ends, 1U, &End::floor), 8);
        }
    }
}
