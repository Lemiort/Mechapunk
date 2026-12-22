// The homes a generated city's habitats hold (task S5b): that every room
// stands in its plan's home unit - the units `HomesOfFloor` keeps - and that
// the building's homes are exactly the plan's kept set. The buildings, their
// rooms and findability are in CityTests.cpp; the styles in CityStyleTests.cpp;
// the streets in CityStreetTests.cpp.

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <utility>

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
}  // namespace

// The units a habitat's rooms stand in come from the architect's plan (task
// S5b): every `Apartment` room's `unit` indexes a home unit of its floor
// whose type maps to the room's class, a dorm room's unit is a `DormRoom`,
// the ground floor's rooms stand in shop units, and the rooms are exactly
// the homes `HomesOfFloor` keeps - the plan's cut up to the frames the view
// draws. The interior is recomputed the way `MakeHabitat` plans it:
// `HabitatPlanParams` with the habitats' demand, a dormitory's read as the
// lab's dorm.
// REQ-127
TEST(City, HomesStandInTheirPlanUnits) {
    const sim::City city = Generate(11, 250);
    const std::array<std::uint16_t, 4> demand{40, 30, 20, 10};
    for (const sim::Building& building : city.buildings) {
        if (building.kind != sim::BuildingKind::Habitat) {
            continue;
        }
        mechapunk::KitParams plan =
            mechapunk::HabitatPlanParams(building, demand);
        if (building.name.starts_with("Dormitory")) {
            plan.style = mechapunk::LabStyle::Dorm;
            plan = mechapunk::Clamped(plan);
        }
        const mechapunk::LabInterior interior = mechapunk::PlanInterior(plan);
        // The home units the rooms stand in, as (floor, unit) pairs: the
        // `HomesOfFloor` list `RoomsOfPlan` reads.
        std::set<std::pair<std::uint32_t, std::uint32_t>> planned;
        for (std::size_t index = 0; index < interior.floors.size(); ++index) {
            const std::uint32_t floor = static_cast<std::uint32_t>(index);
            for (const auto& [unit, kind] :
                 mechapunk::HomesOfFloor(building, interior.floors[index], floor)) {
                planned.emplace(floor, static_cast<std::uint32_t>(unit));
            }
        }
        std::set<std::pair<std::uint32_t, std::uint32_t>> rooms;
        for (const sim::Room& room : building.rooms) {
            ASSERT_LT(room.floor, interior.floors.size()) << room.name;
            const mechapunk::LabFloorPlan& floorPlan =
                interior.floors[room.floor];
            ASSERT_LT(room.unit, floorPlan.units.size()) << room.name;
            const mechapunk::LabUnit& unit = floorPlan.units[room.unit];
            if (room.kind == sim::RoomKind::Apartment) {
                EXPECT_EQ(mechapunk::ClassOf(unit.kind), room.apartmentClass)
                    << room.name;
                if (room.apartmentClass == sim::ApartmentClass::Dorm) {
                    EXPECT_EQ(unit.kind, mechapunk::LabSpace::DormRoom)
                        << room.name;
                }
                EXPECT_TRUE(rooms.emplace(room.floor, room.unit).second)
                    << room.name;
            } else {
                // Stores and empty units stand in the shopfront's units.
                EXPECT_TRUE(mechapunk::IsShop(unit.kind)) << room.name;
            }
        }
        EXPECT_EQ(rooms, planned) << building.name;
    }
}

// A generated habitat's homes are exactly what its plan keeps (task S5c
// restatement, 2026-12-09): this test used to compare the home count against
// the plates' way - `PlateOf` + `FitClass` + `HomesOn`, within half - because
// S5b's plan cut denser than the old plates and the count had to stay near.
// S5c deleted the plates from the generation (`BuildingForm` is gone), so the
// band has no other end to its side and the test is restated off the plan's
// kept set: the building's `Apartment` rooms are exactly the `HomesOfFloor`
// homes of every floor - the same list `RoomsOfPlan` makes rooms from - in
// count and class, which pins the read the plates once bounded.
TEST(City, HomesPerHabitatStayInWhatTheirPlanKeeps) {
    const sim::City city = Generate(11, 250);
    const std::array<std::uint16_t, 4> demand{40, 30, 20, 10};
    std::uint32_t planHomes = 0;
    std::uint32_t builtHomes = 0;
    for (const sim::Building& building : city.buildings) {
        if (building.kind != sim::BuildingKind::Habitat) {
            continue;
        }
        const bool dormitory = building.name.starts_with("Dormitory");
        // The interior the building's rooms were read off, the way
        // `MakeHabitat` plans it: a dormitory's read as the lab's dorm.
        mechapunk::KitParams plan =
            mechapunk::HabitatPlanParams(building, demand);
        if (dormitory) {
            plan.style = mechapunk::LabStyle::Dorm;
            plan = mechapunk::Clamped(plan);
        }
        const mechapunk::LabInterior interior = mechapunk::PlanInterior(plan);
        // What the plan keeps and what the building holds: the homes of
        // every floor, by floor (the class of every room is pinned by
        // `HomesStandInTheirPlanUnits` above).
        std::map<std::uint32_t, std::uint32_t> kept;
        std::uint32_t homes = 0;
        for (std::size_t index = 0; index < interior.floors.size(); ++index) {
            const std::uint32_t floor = static_cast<std::uint32_t>(index);
            for (const auto& [unit, kind] :
                 mechapunk::HomesOfFloor(building, interior.floors[index], floor)) {
                (void)unit;
                (void)kind;
                ++kept[floor];
                ++homes;
            }
        }
        std::map<std::uint32_t, std::uint32_t> built;
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Apartment) {
                ++built[room.floor];
                ++builtHomes;
            }
        }
        EXPECT_EQ(built, kept) << building.name;
        planHomes += homes;
    }
    EXPECT_GT(planHomes, 0U);
    EXPECT_EQ(builtHomes, planHomes) << "the rooms and the plan disagree";
}