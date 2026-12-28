// REQ-304
// City Hall as the building kit makes it (KitCivic.cpp): its masses, and windows
// that look into rooms.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "BuildingKit.hpp"
#include "mechapunk/sim/Settings.hpp"

using mechapunk::KitParams;
using mechapunk::LabStyle;
using mechapunk::PieceKind;

// REQ-304: City Hall is floors of rooms under two towers and a lower one set back
// between them, all higher than any home the default settings allow.
TEST(CityHallKit, CityHallIsTwoTowersWithARecessBetween) {
    const KitParams params = mechapunk::DefaultsOf(LabStyle::CityHall);
    const auto masses = mechapunk::MassingOf(params);
    // The masses over the block: the towers to the roof, the recess lower.
    const auto above = [&](std::uint32_t floor) {
        std::vector<mechapunk::Mass> found;
        std::ranges::copy_if(masses, std::back_inserter(found), [&](const mechapunk::Mass& mass) {
            return mass.firstFloor <= floor && floor < mass.endFloor;
        });
        std::ranges::sort(found, {}, &mechapunk::Mass::x0);
        return found;
    };
    const auto offices = above(mechapunk::kCityHallBlockFloors);
    ASSERT_EQ(offices.size(), 3U);
    const auto top = above(params.floors - 1);
    ASSERT_EQ(top.size(), 2U);
    EXPECT_EQ(offices[0].x0, 0);
    EXPECT_EQ(offices[2].x1, static_cast<int>(params.lotWidth));
    for (const std::size_t tower : {0U, 1U}) {
        EXPECT_EQ(top[tower].z1 - top[tower].z0, static_cast<int>(params.lotDepth));
        EXPECT_EQ(top[tower].x0, offices[tower * 2].x0);
        EXPECT_EQ(top[tower].x1, offices[tower * 2].x1);
    }
    auto middle = offices[1];
    EXPECT_EQ(middle.x0, offices[0].x1);
    EXPECT_EQ(middle.x1, offices[2].x0);
    EXPECT_GT(middle.z0, offices[0].z0);
    EXPECT_LT(middle.z1, offices[0].z1);
    // The works of the clock stand on it.
    for (const auto& mass : masses) {
        if (mass.x0 == middle.x0 && mass.x1 == middle.x1 && mass.firstFloor > middle.firstFloor) {
            middle.endFloor = std::max(middle.endFloor, mass.endFloor);
        }
    }
    EXPECT_LT(middle.endFloor, params.floors);
    const mechapunk::sim::CitySettings city;
    // A habitat's rooms start on its first floor: one more than the setting.
    const auto highestHome = static_cast<std::uint32_t>(std::max(city.maxFloors, city.maxCentralFloors)) + 1U;
    EXPECT_GE(middle.endFloor, highestHome + 3U);
}

// REQ-304: what is lit in City Hall's towers is a window with a room behind it, on
// every side and set back from the face of the wall round it.
TEST(CityHallKit, CityHallsTowersHaveWindowsOnEverySide) {
    const KitParams params = mechapunk::DefaultsOf(LabStyle::CityHall);
    const auto pieces = mechapunk::GenerateBuilding(params);
    const float above = static_cast<float>(mechapunk::kCityHallBlockFloors + 1) * params.floorHeight;
    std::array<int, 4> sides{};
    for (const auto& piece : pieces) {
        if (piece.kind != PieceKind::Glass || piece.minimum.y < above) {
            EXPECT_FALSE(piece.paint == mechapunk::Paint::WarmLight && piece.kind != PieceKind::Furniture &&
                         piece.minimum.y >= above);
            continue;
        }
        EXPECT_EQ(piece.paint, mechapunk::Paint::OfKind);
        const glm::vec3 size = piece.maximum - piece.minimum;
        const bool alongX = size.z < size.x;
        const float out = alongX ? piece.minimum.z : piece.minimum.x;
        ++sides.at((alongX ? 0U : 2U) + (out > 0.0F ? 0U : 1U));
        const float face = std::max(std::abs(alongX ? piece.minimum.z : piece.minimum.x),
                                    std::abs(alongX ? piece.maximum.z : piece.maximum.x));
        // The block under the window stands out before the glass.
        EXPECT_TRUE(std::ranges::any_of(pieces, [&](const auto& other) {
            const float reach = std::max(std::abs(alongX ? other.minimum.z : other.minimum.x),
                                         std::abs(alongX ? other.maximum.z : other.maximum.x));
            const bool same = (alongX ? other.minimum.z : other.minimum.x) * out > 0.0F;
            return other.kind == PieceKind::Parapet && same && std::abs(other.maximum.y - piece.minimum.y) < 0.01F &&
                   reach > face + 0.1F &&
                   (alongX ? other.minimum.x < piece.maximum.x && other.maximum.x > piece.minimum.x
                           : other.minimum.z < piece.maximum.z && other.maximum.z > piece.minimum.z);
        })) << "flush glass on floor " << piece.floor;
    }
    for (const int panes : sides) {
        EXPECT_GT(panes, 100);
    }
}

// REQ-304: nothing but its own mullions stands before a window in the panels, on
// the floors with rooms too, and an open floor cuts the panels but keeps them.
TEST(CityHallKit, NothingCoversCityHallsWindows) {
    const KitParams params = mechapunk::DefaultsOf(LabStyle::CityHall);
    const auto pieces = mechapunk::GenerateBuilding(params);
    const float halfW = static_cast<float>(params.lotWidth) * 0.5F;
    const float halfD = static_cast<float>(params.lotDepth) * 0.5F;
    const float recess = halfD - static_cast<float>(mechapunk::kCityHallRecessMeters);
    int panes = 0;
    for (const auto& pane : pieces) {
        if (pane.kind != PieceKind::Glass) {
            continue;
        }
        const glm::vec3 size = pane.maximum - pane.minimum;
        const bool alongX = size.z < size.x;
        const auto reachOf = [&](const mechapunk::KitPiece& piece) {
            const float sign = (alongX ? pane.minimum.z : pane.minimum.x) > 0.0F ? 1.0F : -1.0F;
            return std::max(sign * (alongX ? piece.minimum.z : piece.minimum.x), sign * (alongX ? piece.maximum.z : piece.maximum.x));
        };
        const float face = reachOf(pane);
        const bool between = alongX && face < halfD - 1.0F && face > recess;
        if (face < (alongX ? halfD : halfW) && !between) {
            continue;  // A window of the wall behind the panels.
        }
        ++panes;
        for (const auto& other : pieces) {
            const float before = reachOf(other) - face;
            const float across = alongX ? std::min(other.maximum.x, pane.maximum.x) - std::max(other.minimum.x, pane.minimum.x)
                                        : std::min(other.maximum.z, pane.maximum.z) - std::max(other.minimum.z, pane.minimum.z);
            const float up = std::min(other.maximum.y, pane.maximum.y) - std::max(other.minimum.y, pane.minimum.y);
            EXPECT_FALSE(before > 0.001F && before < 1.0F && across > 0.02F && up > 0.02F &&
                         other.paint != mechapunk::Paint::Dark)
                << "floor " << pane.floor << " at " << pane.minimum.x << ", " << pane.minimum.z;
        }
    }
    EXPECT_GT(panes, 800);
    constexpr std::uint32_t kOpen = 20;
    const float cut = (static_cast<float>(kOpen) * params.floorHeight) + 1.6F;
    EXPECT_TRUE(std::ranges::any_of(pieces, [&](const auto& piece) {
        return piece.floor > kOpen && piece.minimum.y < cut && !mechapunk::GoneAbove(piece, kOpen, cut);
    }));
}
