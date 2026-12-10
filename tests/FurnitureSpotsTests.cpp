// The spots a room's occupants take, from the unit's furniture (task S6,
// step S6c): every spot of a furnished home lies inside its unit's rectangle
// and clear of every wall of its floor, and the spots the room's residents
// take stand on the furniture - a room with a bed keeps the bed first, as
// `homeWalk` and `SpotFor` read it, a studio whose bed placement failed keeps
// its seats. The patch itself in app/FurnitureSpots.cpp; the re-plan's
// alignment in InteriorCutTests.cpp.

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "FurnitureSpots.hpp"
#include "Interior.hpp"
#include "InteriorCut.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::City Generate(std::uint64_t seed, std::uint32_t residents) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity({.residents = residents}, random, ids);
}

// The floor's wall pieces - outside walls, party walls and partitions - in
// lot metres, as the pieces carry them.
std::vector<const mechapunk::KitPiece*> WallsOf(const mechapunk::InteriorRead& read,
                                                std::uint32_t floor) {
    std::vector<const mechapunk::KitPiece*> walls;
    for (const mechapunk::KitPiece& piece : read.pieces) {
        if (piece.floor == floor &&
            (piece.kind == mechapunk::PieceKind::Wall ||
             piece.kind == mechapunk::PieceKind::Partition)) {
            walls.push_back(&piece);
        }
    }
    return walls;
}

bool Inside(const mechapunk::KitPiece& box, float x, float z) {
    return x > box.minimum.x && x < box.maximum.x && z > box.minimum.z &&
           z < box.maximum.z;
}

}  // namespace

// Every spot of every furnished home lies inside its unit's rectangle and
// outside every wall of its floor - the bed on its piece, the overflow on
// the unit's free floor, the staff behind their counter.
TEST(FurnitureSpots, HomeSpotsLieInsideTheirUnit) {
    const sim::City city = Generate(11, 250);
    std::size_t checked = 0;
    for (const sim::Building& building : city.buildings) {
        if (building.kind != sim::BuildingKind::Habitat) {
            continue;
        }
        // A generated city holds no site: the re-plan reads at the
        // building's own height.
        const mechapunk::InteriorReplan replan =
            mechapunk::ReplanInterior(building, {});
        for (std::uint32_t floor = 0; floor < replan.floorRead.size(); ++floor) {
            mechapunk::FloorPlan plan = mechapunk::PlanFloor(building, floor);
            mechapunk::PatchFloorSpots(plan, building, replan, floor);
            const std::vector<const mechapunk::KitPiece*> walls =
                WallsOf(replan.reads.at(replan.floorRead.at(floor)), floor);
            for (const sim::Room& room : building.rooms) {
                if (room.floor != floor ||
                    room.kind != sim::RoomKind::Apartment) {
                    continue;
                }
                const mechapunk::LabRect rect =
                    mechapunk::UnitRectOf(replan, floor, room.unit);
                for (const mechapunk::RoomPlan& roomPlan : plan.rooms) {
                    if (roomPlan.room != room.id) {
                        continue;
                    }
                    for (const mechapunk::Spot& spot : roomPlan.spots) {
                        ++checked;
                        EXPECT_GE(spot.position.x, rect.x0) << room.name;
                        EXPECT_LE(spot.position.x, rect.x1) << room.name;
                        EXPECT_GE(spot.position.z, rect.z0) << room.name;
                        EXPECT_LE(spot.position.z, rect.z1) << room.name;
                        for (const mechapunk::KitPiece* wall : walls) {
                            EXPECT_FALSE(
                                Inside(*wall, spot.position.x,
                                       spot.position.z))
                                << room.name;
                        }
                    }
                }
            }
        }
    }
    EXPECT_GT(checked, 0U);
}

// Residents asleep stand on beds: every lying spot of an apartment is on a
// bed piece, above the floor, and a room whose unit holds a bed keeps the
// order `homeWalk` and `SpotFor` read - the bed first. A studio whose bed
// placement failed (the placer's fallbacks can all fail) keeps its seats
// first instead; the spots come from the furniture that is there.
TEST(FurnitureSpots, ApartmentSpotsLieOnTheirFurniture) {
    const sim::City city = Generate(11, 250);
    std::size_t checked = 0;
    for (const sim::Building& building : city.buildings) {
        if (building.kind != sim::BuildingKind::Habitat) {
            continue;
        }
        const mechapunk::InteriorReplan replan =
            mechapunk::ReplanInterior(building, {});
        for (std::uint32_t floor = 0; floor < replan.floorRead.size(); ++floor) {
            mechapunk::FloorPlan patched =
                mechapunk::PlanFloor(building, floor);
            mechapunk::PatchFloorSpots(patched, building, replan, floor);
            const mechapunk::InteriorRead& read =
                replan.reads.at(replan.floorRead.at(floor));
            for (const sim::Room& room : building.rooms) {
                if (room.floor != floor ||
                    room.kind != sim::RoomKind::Apartment) {
                    continue;
                }
                const mechapunk::RoomPlan* roomPlan = nullptr;
                for (const mechapunk::RoomPlan& candidate : patched.rooms) {
                    if (candidate.room == room.id) {
                        roomPlan = &candidate;
                    }
                }
                ASSERT_NE(roomPlan, nullptr) << room.name;
                ASSERT_FALSE(roomPlan->spots.empty()) << room.name;
                bool bedFound = false;
                for (const mechapunk::Spot& spot : roomPlan->spots) {
                    if (spot.pose != mechapunk::Pose::Lying) {
                        continue;
                    }
                    bedFound = true;
                    EXPECT_GT(spot.position.y, 0.5F) << room.name;
                    bool onBed = false;
                    for (const mechapunk::KitPiece& piece : read.pieces) {
                        if (piece.floor == room.floor &&
                            piece.kind == mechapunk::PieceKind::Furniture &&
                            (piece.ornament == mechapunk::Ornament::Bed ||
                             piece.ornament == mechapunk::Ornament::BedSingle ||
                             piece.ornament ==
                                 mechapunk::Ornament::HospitalBed) &&
                            Inside(piece, spot.position.x,
                                   spot.position.z)) {
                            onBed = true;
                        }
                    }
                    EXPECT_TRUE(onBed) << room.name;
                }
                if (bedFound) {
                    EXPECT_EQ(roomPlan->spots.at(0).pose,
                              mechapunk::Pose::Lying)
                        << room.name;
                }
                ++checked;
            }
        }
    }
    EXPECT_GT(checked, 0U);
}
