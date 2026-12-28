// The neon signs over the ground floor's shops: over their doors, clear of the
// glass, each in a place of its own.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

#include "BuildingKit.hpp"
#include "FloorRooms.hpp"
#include "InteriorCut.hpp"
#include "ShopSigns.hpp"
#include "StreetDoor.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;
using mechapunk::KitPiece;
using mechapunk::PieceKind;

// REQ-297
TEST(ShopSigns, AShopsSignHangsOverItsDoorClearOfTheGlass) {
    std::size_t overDoors = 0;
    std::size_t shops = 0;
    for (const std::uint64_t seed : {11U, 12U, 13U}) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 800});
        for (const sim::Building& building : world.State().city.buildings) {
            if (!mechapunk::HasKit(building.style)) {
                continue;  // The station has no plan of rooms.
            }
            const mechapunk::KitParams params = mechapunk::DrawnParamsOf(building);
            const auto pieces = mechapunk::GenerateBuilding(params);
            const auto signs = mechapunk::ShopSignsOf(building, params, pieces);
            const auto replan = mechapunk::ReplanInterior(building, {}, false);
            const auto rooms = mechapunk::RoomsOfFloor(building, replan, 0);
            ASSERT_EQ(signs.size(), rooms.size()) << building.name;
            const auto holdsShop = [&](const mechapunk::ShopSign& sign) {
                const auto room = std::ranges::find(building.rooms, sign.room, &sim::Room::id);
                return room != building.rooms.end() &&
                       (sim::IsVenue(room->kind) || room->kind == sim::RoomKind::VacantStore);
            };
            for (std::size_t index = 0; index < signs.size(); ++index) {
                const mechapunk::ShopSign& sign = signs[index];
                if (!holdsShop(sign)) {
                    continue;
                }
                ++shops;
                const std::string where = building.name + " style " + std::to_string(static_cast<int>(params.style)) +
                                          " sign x " + std::to_string(sign.base.x) + " width " + std::to_string(sign.width);
                if (sign.overDoor) {
                    ++overDoors;
                    const auto way = mechapunk::WayOutOf(replan, 0, rooms[index], std::numeric_limits<std::size_t>::max());
                    ASSERT_FALSE(way.empty()) << where;
                    EXPECT_NEAR(sign.base.x, way.back().position.x, 0.01F) << where;
                }
                const float low = sign.base.x - (sign.width * 0.5F);
                const float high = sign.base.x + (sign.width * 0.5F);
                for (const KitPiece& piece : pieces) {
                    if (piece.minimum.x >= high - 0.01F || piece.maximum.x <= low + 0.01F || piece.maximum.z < 0.0F) {
                        continue;
                    }
                    // Not before the ground floor's glass, nor sunk into the front.
                    if (piece.floor == 0 && (piece.kind == PieceKind::Glass || piece.kind == PieceKind::Panorama)) {
                        EXPECT_GE(sign.base.y, piece.maximum.y) << where;
                    }
                    EXPECT_FALSE(piece.minimum.y < sign.base.y + mechapunk::kShopSignHeight &&
                                 piece.maximum.y > sign.base.y &&
                                 piece.maximum.z > sign.base.z - (mechapunk::kShopSignDepth * 0.5F))
                        << where << " in a piece of kind " << static_cast<int>(piece.kind);
                }
                for (std::size_t other = index + 1; other < signs.size(); ++other) {
                    if (holdsShop(signs[other])) {
                        EXPECT_GE(std::abs(signs[other].base.x - sign.base.x), (signs[other].width + sign.width) * 0.5F)
                            << where << " meets the next";
                    }
                }
            }
        }
    }
    EXPECT_GT(shops, 50U);
    EXPECT_GT(overDoors, 40U);
}
