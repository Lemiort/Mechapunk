// The plates of every style (task R, step R1; task S5c moved the sim's copy
// here, to the app's own): that they stay in the footprint, keep the ground
// floor whole, give workplaces rectangular arms, and that a skyscraper has
// machine floors that hold nothing.

#include <gtest/gtest.h>

#include <cstdint>

#include "Plates.hpp"

namespace sim = mechapunk::sim;

namespace {

constexpr sim::BuildingStyle kStyles[] = {
    sim::BuildingStyle::Slab,       sim::BuildingStyle::Setback,
    sim::BuildingStyle::Terraced,   sim::BuildingStyle::Gallery,
    sim::BuildingStyle::PointTower, sim::BuildingStyle::Skyscraper,
    sim::BuildingStyle::TwinTowers, sim::BuildingStyle::Shed};

}  // namespace

TEST(Plates, PlatesStayInTheFootprint) {
    for (const sim::BuildingStyle style : kStyles) {
        const mechapunk::CorePlace core = mechapunk::CoreOf(style);
        const std::uint32_t most = mechapunk::MaxArmBays(core);
        for (const sim::BuildingKind kind :
             {sim::BuildingKind::Habitat, sim::BuildingKind::Workplace}) {
            for (std::uint64_t id = 1; id < 40; id += 7) {
                for (std::uint32_t floors = 1; floors <= 60; ++floors) {
                    for (std::uint32_t floor = 0; floor < floors; ++floor) {
                        const mechapunk::FloorPlate plate =
                            mechapunk::PlateOf(kind, style, sim::EntityId{id}, floors, floor);
                        std::uint32_t total = 0;
                        for (std::size_t side = 0; side < mechapunk::kPlateSides; ++side) {
                            EXPECT_LE(plate.bays.at(side), most);
                            if (core == mechapunk::CorePlace::West && side >= mechapunk::kWestFront) {
                                EXPECT_EQ(plate.bays.at(side), 0) << "a west core has no west arm";
                            }
                            total += plate.bays.at(side);
                        }
                        EXPECT_GT(total, 0U) << "every floor has rooms or machines";
                        if (floor == 0) {
                            for (std::size_t side = 0; side < mechapunk::kPlateSides; ++side) {
                                const bool used =
                                    core == mechapunk::CorePlace::Middle || side < mechapunk::kWestFront;
                                EXPECT_EQ(plate.bays.at(side), used ? most : 0U)
                                    << "the ground floor is whole";
                            }
                            EXPECT_FALSE(plate.plant);
                            EXPECT_FALSE(plate.slimCore);
                        }
                        if (kind == sim::BuildingKind::Workplace) {
                            for (std::size_t side = 0; side < mechapunk::kPlateSides; side += 2) {
                                const auto front = plate.bays.at(side);
                                const auto back = plate.bays.at(side + 1);
                                EXPECT_TRUE(front == back || front == 0 || back == 0)
                                    << "a workspace is a rectangle";
                            }
                        }
                    }
                }
            }
        }
    }
}

TEST(Plates, ClassesFitTheFloor) {
    const mechapunk::FloorPlate slab{.bays = {6, 6, 0, 0}};
    EXPECT_EQ(mechapunk::HomesOn(slab, sim::ApartmentClass::Dorm), 12U);
    EXPECT_EQ(mechapunk::HomesOn(slab, sim::ApartmentClass::Studio), 6U);
    EXPECT_EQ(mechapunk::HomesOn(slab, sim::ApartmentClass::OneBedroom), 4U);
    EXPECT_EQ(mechapunk::HomesOn(slab, sim::ApartmentClass::TwoBedroom), 2U);
    EXPECT_EQ(mechapunk::HomesOn(slab, sim::ApartmentClass::Penthouse), 1U);
    EXPECT_EQ(mechapunk::WorkspacesOn(slab), 2U);
    EXPECT_EQ(mechapunk::StoresOn(slab), 4U);
    // A point tower's wings are too short for a two-bedroom flat.
    const mechapunk::FloorPlate tower{.bays = {3, 3, 3, 3}};
    EXPECT_EQ(mechapunk::HomesOn(tower, sim::ApartmentClass::TwoBedroom), 0U);
    EXPECT_EQ(mechapunk::FitClass(tower, sim::ApartmentClass::TwoBedroom),
              sim::ApartmentClass::OneBedroom);
    EXPECT_EQ(mechapunk::HomesOn(tower, sim::ApartmentClass::Studio), 4U);
    EXPECT_EQ(mechapunk::WorkspacesOn(tower), 2U);
    EXPECT_EQ(mechapunk::WingsOn(tower), 2U);
    // A gallery block has homes on one side only.
    const mechapunk::FloorPlate gallery{.bays = {0, 6, 0, 0}};
    EXPECT_EQ(mechapunk::HomesOn(gallery, sim::ApartmentClass::Dorm), 6U);
    mechapunk::FloorPlate plant = tower;
    plant.plant = true;
    EXPECT_EQ(mechapunk::HomesOn(plant, sim::ApartmentClass::Dorm), 0U);
    EXPECT_EQ(mechapunk::WorkspacesOn(plant), 0U);
}

// A skyscraper has machine floors that hold nothing (task R's height rules
// moved to CityStyleTests with the rest of the `StyleOf` checks; S5c).
TEST(Plates, SkyscraperHasMachineFloors) {
    bool plantFloor = false;
    for (std::uint32_t floor = 0; floor < 40; ++floor) {
        plantFloor = plantFloor || mechapunk::PlateOf(sim::BuildingKind::Habitat,
                                                      sim::BuildingStyle::Skyscraper,
                                                      sim::EntityId{3}, 40, floor)
                                             .plant;
    }
    EXPECT_TRUE(plantFloor);
}