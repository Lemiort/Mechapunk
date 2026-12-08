// The homes a generated city's habitats hold (task S5b): that every room
// stands in its plan's home unit - the units `HomesOfFloor` keeps - and that
// the city's homes stay near what the plates gave. The buildings, their rooms
// and findability are in CityTests.cpp; the styles in CityStyleTests.cpp; the
// streets in CityStreetTests.cpp.

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <set>
#include <utility>

#include "mechapunk/sim/BuildingForm.hpp"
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

// A generated habitat's homes stay near what the plates gave (task S5b): the
// plan cuts a floor's homes by its own kit and packs it denser than the old
// `HomesOn` counts did, but the city's home count stays within half of what
// the plates' way would have held.
TEST(City, HomesPerHabitatStayNearThePlates) {
    const sim::City city = Generate(11, 250);
    std::uint32_t planHomes = 0;
    std::uint32_t plateHomes = 0;
    for (const sim::Building& building : city.buildings) {
        if (building.kind != sim::BuildingKind::Habitat) {
            continue;
        }
        const bool dormitory = building.name.starts_with("Dormitory");
        std::uint32_t homes = 0;
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Apartment) {
                ++homes;
            }
        }
        // What the plates gave the old way: one wanted class per floor by
        // the height rule (a dormitory's floors are dorm beds on every
        // floor), fitted to the plate and counted with `HomesOn`.
        std::uint32_t plates = 0;
        const std::uint32_t upper = building.floors - 1;
        const std::uint32_t first = dormitory ? 0 : 1;
        for (std::uint32_t floor = first; floor < building.floors; ++floor) {
            const sim::FloorPlate plate = sim::PlateOf(building, floor);
            sim::ApartmentClass wanted = sim::ApartmentClass::TwoBedroom;
            if (dormitory) {
                wanted = sim::ApartmentClass::Dorm;
            } else if (floor * 3 <= upper) {
                wanted = sim::ApartmentClass::Studio;
            } else if (floor * 3 <= upper * 2) {
                wanted = sim::ApartmentClass::OneBedroom;
            }
            plates += sim::HomesOn(plate, sim::FitClass(plate, wanted));
        }
        planHomes += homes;
        plateHomes += plates;
    }
    EXPECT_GT(planHomes, 0U);
    EXPECT_GT(plateHomes, 0U);
    EXPECT_GE(planHomes, plateHomes / 2) << "the plan lost more than half";
    EXPECT_LE(planHomes, plateHomes + plateHomes / 2)
        << "the plan packed more than half past the plates";
}