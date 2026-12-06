// The plates of every style (task R, step R1): that they stay in the
// footprint, keep the ground floor whole, give workplaces rectangular arms,
// and that a generated city fills each floor with what its plate holds.

#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <utility>

#include "mechapunk/sim/BuildingForm.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Random.hpp"

namespace sim = mechapunk::sim;

namespace {

constexpr sim::BuildingStyle kStyles[] = {
    sim::BuildingStyle::Slab,       sim::BuildingStyle::Setback,
    sim::BuildingStyle::Terraced,   sim::BuildingStyle::Gallery,
    sim::BuildingStyle::Stacked,    sim::BuildingStyle::Staggered,
    sim::BuildingStyle::PointTower, sim::BuildingStyle::Skyscraper,
    sim::BuildingStyle::TwinTowers, sim::BuildingStyle::Shed};

}  // namespace

TEST(BuildingForm, PlatesStayInTheFootprint) {
    for (const sim::BuildingStyle style : kStyles) {
        const sim::CorePlace core = sim::CoreOf(style);
        const std::uint32_t most = sim::MaxArmBays(core);
        for (const sim::BuildingKind kind :
             {sim::BuildingKind::Habitat, sim::BuildingKind::Workplace}) {
            for (std::uint64_t id = 1; id < 40; id += 7) {
                for (std::uint32_t floors = 1; floors <= 60; ++floors) {
                    for (std::uint32_t floor = 0; floor < floors; ++floor) {
                        const sim::FloorPlate plate =
                            sim::PlateOf(kind, style, sim::EntityId{id}, floors, floor);
                        std::uint32_t total = 0;
                        for (std::size_t side = 0; side < sim::kPlateSides; ++side) {
                            EXPECT_LE(plate.bays.at(side), most);
                            if (core == sim::CorePlace::West && side >= sim::kWestFront) {
                                EXPECT_EQ(plate.bays.at(side), 0) << "a west core has no west arm";
                            }
                            total += plate.bays.at(side);
                        }
                        EXPECT_GT(total, 0U) << "every floor has rooms or machines";
                        if (floor == 0) {
                            for (std::size_t side = 0; side < sim::kPlateSides; ++side) {
                                const bool used =
                                    core == sim::CorePlace::Middle || side < sim::kWestFront;
                                EXPECT_EQ(plate.bays.at(side), used ? most : 0U)
                                    << "the ground floor is whole";
                            }
                            EXPECT_FALSE(plate.plant);
                            EXPECT_FALSE(plate.slimCore);
                        }
                        if (kind == sim::BuildingKind::Workplace) {
                            for (std::size_t side = 0; side < sim::kPlateSides; side += 2) {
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

TEST(BuildingForm, ClassesFitTheFloor) {
    const sim::FloorPlate slab{.bays = {6, 6, 0, 0}};
    EXPECT_EQ(sim::HomesOn(slab, sim::ApartmentClass::Dorm), 12U);
    EXPECT_EQ(sim::HomesOn(slab, sim::ApartmentClass::Studio), 6U);
    EXPECT_EQ(sim::HomesOn(slab, sim::ApartmentClass::OneBedroom), 4U);
    EXPECT_EQ(sim::HomesOn(slab, sim::ApartmentClass::TwoBedroom), 2U);
    EXPECT_EQ(sim::HomesOn(slab, sim::ApartmentClass::Penthouse), 1U);
    EXPECT_EQ(sim::WorkspacesOn(slab), 2U);
    EXPECT_EQ(sim::StoresOn(slab), 4U);
    // A point tower's wings are too short for a two-bedroom flat.
    const sim::FloorPlate tower{.bays = {3, 3, 3, 3}};
    EXPECT_EQ(sim::HomesOn(tower, sim::ApartmentClass::TwoBedroom), 0U);
    EXPECT_EQ(sim::FitClass(tower, sim::ApartmentClass::TwoBedroom),
              sim::ApartmentClass::OneBedroom);
    EXPECT_EQ(sim::HomesOn(tower, sim::ApartmentClass::Studio), 4U);
    EXPECT_EQ(sim::WorkspacesOn(tower), 2U);
    EXPECT_EQ(sim::WingsOn(tower), 2U);
    // A gallery block has homes on one side only.
    const sim::FloorPlate gallery{.bays = {0, 6, 0, 0}};
    EXPECT_EQ(sim::HomesOn(gallery, sim::ApartmentClass::Dorm), 6U);
    sim::FloorPlate plant = tower;
    plant.plant = true;
    EXPECT_EQ(sim::HomesOn(plant, sim::ApartmentClass::Dorm), 0U);
    EXPECT_EQ(sim::WorkspacesOn(plant), 0U);
}

// Tall buildings get towers, low workshops sheds, and a skyscraper has
// machine floors that hold nothing.
TEST(BuildingForm, StylesFollowTheHeight) {
    std::map<sim::BuildingStyle, int> tall;
    for (std::uint64_t id = 1; id < 200; ++id) {
        ++tall[sim::StyleOf(sim::BuildingKind::Habitat, sim::EntityId{id}, 30)];
        const sim::BuildingStyle low =
            sim::StyleOf(sim::BuildingKind::Workplace, sim::EntityId{id}, 2);
        EXPECT_NE(low, sim::BuildingStyle::Skyscraper);
        EXPECT_NE(sim::StyleOf(sim::BuildingKind::Workplace, sim::EntityId{id}, 9),
                  sim::BuildingStyle::Shed);
        EXPECT_NE(sim::StyleOf(sim::BuildingKind::Habitat, sim::EntityId{id}, 9),
                  sim::BuildingStyle::Shed);
    }
    EXPECT_GT(tall[sim::BuildingStyle::Skyscraper], 40);
    EXPECT_GT(tall.size(), 5U);
    bool plantFloor = false;
    for (std::uint32_t floor = 0; floor < 40; ++floor) {
        plantFloor = plantFloor || sim::PlateOf(sim::BuildingKind::Habitat,
                                                sim::BuildingStyle::Skyscraper,
                                                sim::EntityId{3}, 40, floor)
                                       .plant;
    }
    EXPECT_TRUE(plantFloor);
}

// What a generated city puts on each floor is what that floor's plate holds:
// never more homes than fit, and every apartment's class fits its floor.
TEST(BuildingForm, GeneratedFloorsHoldWhatTheirPlatesHold) {
    for (const std::uint64_t seed : {1ULL, 9ULL}) {
        sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
        sim::EntityIdAllocator ids;
        const sim::City city = sim::GenerateCity({.residents = 3000}, random, ids);
        for (const sim::Building& building : city.buildings) {
            std::map<std::uint32_t, std::pair<sim::ApartmentClass, std::uint32_t>> homes;
            std::map<std::uint32_t, std::uint32_t> workspaces;
            for (const sim::Room& room : building.rooms) {
                if (room.kind == sim::RoomKind::Apartment) {
                    auto& [kind, count] = homes[room.floor];
                    kind = room.apartmentClass;
                    ++count;
                } else if (room.kind == sim::RoomKind::Workspace) {
                    ++workspaces[room.floor];
                }
            }
            for (const auto& [floor, home] : homes) {
                const sim::FloorPlate plate = sim::PlateOf(building, floor);
                EXPECT_EQ(sim::FitClass(plate, home.first), home.first) << building.name;
                EXPECT_EQ(home.second, sim::HomesOn(plate, home.first))
                    << building.name << " floor " << floor;
            }
            for (const auto& [floor, count] : workspaces) {
                EXPECT_LE(count, sim::WorkspacesOn(sim::PlateOf(building, floor)))
                    << building.name << " floor " << floor;
            }
        }
    }
}
