// The cutaway's re-plan and cut (task S6, step S6b): the lab's cut keeps the
// open floor's pieces at or under the cut with its furniture whole and an
// ornament's loaded mesh going with its floor; the re-plan of a generated
// building stands on the very plan its rooms were read off, so every room
// with a plan unit has a tile inside its unit - the unit's rectangle,
// shifted by the lot's half-extents the way the pieces are. The homes'
// classes in CityHomesTests.cpp; the view's drawing in app/CityInteriors.cpp.

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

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

// The lab's cut height above the open floor's slab, as the test's params cut
// it: the same formula BuildingLab.cpp's `Regenerate` uses.
float CutAt(std::uint32_t open, const mechapunk::KitParams& params) {
    return (static_cast<float>(open) * params.floorHeight) + params.slabThickness +
           mechapunk::kLabCutHeight;
}

}  // namespace

// The cut (BuildingLab.cpp's `Regenerate`, rule for rule) on synthetic
// pieces with no ornament mesh loaded, and on two with one loaded: floors
// under the open one whole, the open floor cut at the lab's height with its
// furniture whole, nothing above it.
TEST(InteriorCut, TheCutKeepsTheOpenFloorAtOrUnderTheCut) {
    const mechapunk::KitParams params;
    constexpr std::uint32_t open = 1;
    const float cut = CutAt(open, params);
    const std::vector<mechapunk::KitPiece> pieces{
        {.minimum = {0.0F, 0.0F, 0.0F}, .maximum = {2.0F, 3.0F, 2.0F},
         .kind = mechapunk::PieceKind::Slab, .floor = 0},
        {.minimum = {0.0F, 3.2F, 0.0F}, .maximum = {2.0F, 6.0F, 2.0F},
         .kind = mechapunk::PieceKind::Partition, .floor = 1},
        {.minimum = {0.0F, 1.0F, 0.0F}, .maximum = {1.0F, 2.0F, 1.0F},
         .kind = mechapunk::PieceKind::Furniture, .floor = 1},
        {.minimum = {0.0F, cut, 0.0F}, .maximum = {1.0F, 2.0F, 1.0F},
         .kind = mechapunk::PieceKind::Frame, .floor = 1},
        {.minimum = {0.0F, 6.4F, 0.0F}, .maximum = {2.0F, 9.0F, 2.0F},
         .kind = mechapunk::PieceKind::Slab, .floor = 2},
    };
    const std::vector<mechapunk::KitPiece> shown =
        mechapunk::CutPieces(pieces, open, params, mechapunk::KitMeshes{});
    ASSERT_EQ(shown.size(), 3U);
    // Floor 0 whole, floor 1's partition cut to the cut, its furniture whole
    // even past it, the piece starting at or above the cut gone, floor 2 gone.
    EXPECT_EQ(shown[0].maximum.y, 3.0F);
    EXPECT_EQ(shown[1].kind, mechapunk::PieceKind::Partition);
    EXPECT_EQ(shown[1].maximum.y, cut);
    EXPECT_EQ(shown[2].kind, mechapunk::PieceKind::Furniture);
    EXPECT_EQ(shown[2].maximum.y, 2.0F);

    // An ornament with a loaded mesh cannot be cut: it goes with its floor,
    // but the open floor keeps its furniture.
    mechapunk::KitMeshes meshes;
    meshes.bounds.at(static_cast<std::size_t>(mechapunk::Ornament::Door)) =
        mechapunk::KitMeshBounds{};
    meshes.bounds.at(static_cast<std::size_t>(mechapunk::Ornament::Bed)) =
        mechapunk::KitMeshBounds{};
    const std::vector<mechapunk::KitPiece> ornate{
        {.minimum = {0.0F, 0.0F, 0.0F}, .maximum = {1.0F, 2.2F, 1.0F},
         .kind = mechapunk::PieceKind::Partition, .floor = 1,
         .ornament = mechapunk::Ornament::Door},
        {.minimum = {0.0F, 3.2F, 0.0F}, .maximum = {2.0F, 4.2F, 2.0F},
         .kind = mechapunk::PieceKind::Furniture, .floor = 1,
         .ornament = mechapunk::Ornament::Bed},
        {.minimum = {0.0F, 6.4F, 0.0F}, .maximum = {1.0F, 8.0F, 1.0F},
         .kind = mechapunk::PieceKind::Furniture, .floor = 2,
         .ornament = mechapunk::Ornament::Bed},
    };
    const std::vector<mechapunk::KitPiece> kept =
        mechapunk::CutPieces(ornate, open, params, meshes);
    // The door above the open floor goes uncut with its floor; the open
    // floor's bed stays whole past the cut; the bed above goes.
    ASSERT_EQ(kept.size(), 1U);
    EXPECT_EQ(kept[0].ornament, mechapunk::Ornament::Bed);
    EXPECT_EQ(kept[0].maximum.y, 4.2F);
}

// The re-plan of a generated building stands on the very plan its rooms were
// read off (the step text's alignment): every room that saves a plan unit -
// the homes and the stores - has its unit on the floor the building's record
// names, an apartment's unit of the room's class and a store's of a shop,
// and the tile the view picks by - the unit's rectangle shifted by the lot's
// half-extents - is a real rectangle inside the lot.
TEST(InteriorCut, RoomsStandInTheirReplannedUnits) {
    const sim::City city = Generate(11, 250);
    std::size_t checked = 0;
    for (const sim::Building& building : city.buildings) {
        if (building.kind != sim::BuildingKind::Habitat) {
            continue;
        }
        // A generated city holds no site: no project stands, so the re-plan
        // reads at the building's own height.
        const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {});
        ASSERT_EQ(replan.target, building.floors) << building.name;
        ASSERT_EQ(replan.floorRead.size(), building.floors) << building.name;
        for (const sim::Room& room : building.rooms) {
            if (!mechapunk::HasPlanUnit(room.kind)) {
                continue;
            }
            ++checked;
            ASSERT_LT(room.floor, replan.floorRead.size()) << room.name;
            const mechapunk::InteriorRead& read =
                replan.reads.at(replan.floorRead.at(room.floor));
            const mechapunk::LabFloorPlan* floorPlan = nullptr;
            for (const mechapunk::LabFloorPlan& plan : read.interior.floors) {
                if (plan.floor == room.floor) {
                    floorPlan = &plan;
                    break;
                }
            }
            ASSERT_NE(floorPlan, nullptr) << room.name;
            ASSERT_LT(room.unit, floorPlan->units.size()) << room.name;
            const mechapunk::LabUnit& unit = floorPlan->units.at(room.unit);
            if (room.kind == sim::RoomKind::Apartment) {
                EXPECT_EQ(mechapunk::ClassOf(unit.kind), room.apartmentClass)
                    << room.name;
            } else {
                // Stores and empty units stand in the shopfront's units.
                EXPECT_TRUE(mechapunk::IsShop(unit.kind)) << room.name;
            }
            const mechapunk::LabRect rect = mechapunk::UnitRectOf(replan, room.floor, room.unit);
            EXPECT_LT(rect.x0, rect.x1) << room.name;
            EXPECT_LT(rect.z0, rect.z1) << room.name;
            const float halfWidth = static_cast<float>(read.params.lotWidth) * 0.5F;
            const float halfDepth = static_cast<float>(read.params.lotDepth) * 0.5F;
            EXPECT_GE(rect.x0, -halfWidth) << room.name;
            EXPECT_LE(rect.x1, halfWidth) << room.name;
            EXPECT_GE(rect.z0, -halfDepth) << room.name;
            EXPECT_LE(rect.z1, halfDepth) << room.name;
        }
    }
    EXPECT_GT(checked, 0U);
}
