// Buildings and their rooms: what a generated city puts inside its
// buildings and where they stand - every building's frontage on a street
// edge, its lot overlapping no street and no other lot (task X) - plus
// the room counts and jobs, the venue opening hours, sorting and
// findability, and that the same seed gives the same city. The rooms
// themselves are in CityRoomsTests.cpp; the style each building is
// dressed in is in CityStyleTests.cpp; the streets, the route planner
// and the free plots of the grid are in CityStreetTests.cpp; the homes
// a habitat's plan holds are in CityHomesTests.cpp.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <set>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Settings.hpp"
#include "mechapunk/sim/Venues.hpp"

namespace sim = mechapunk::sim;

namespace {
sim::City Generate(std::uint64_t seed, std::uint32_t residents) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity({.residents = residents}, random, ids);
}
}  // namespace

// The seed town's first block carries the dorm style (task S5a), and
// `StyleOf` never gives it; the generated dormitories keep `StyleOf`'s
// style until S6 replaces the plates with the architect's units, which
// this test pins so S6 has to change it deliberately.
// REQ-125
TEST(City, DormitoriesCarryTheDormStyle) {
    sim::CitySettings seedSettings;
    seedSettings.seedTown = 1;
    sim::Pcg32 random = sim::Pcg32::FromSeed(1);
    sim::EntityIdAllocator ids;
    const sim::City seedTown =
        sim::GenerateCity({.residents = 30, .city = seedSettings}, random, ids);
    std::uint32_t seedDorms = 0;
    for (const sim::Building& building : seedTown.buildings) {
        if (building.name == "Dormitory 1") {
            ++seedDorms;
            EXPECT_EQ(building.style, sim::BuildingStyle::Dorm) << building.name;
        }
    }
    EXPECT_EQ(seedDorms, 1U);

    const sim::City city = Generate(11, 250);
    std::uint32_t dorms = 0;
    for (const sim::Building& building : city.buildings) {
        if (building.kind != sim::BuildingKind::Habitat ||
            !building.name.starts_with("Dormitory")) {
            continue;
        }
        ++dorms;
        // Until S6, a generated dormitory wears the style `StyleOf` gives.
        EXPECT_EQ(building.style,
                  sim::StyleOf(building.kind, building.id, building.floors))
            << building.name;
        EXPECT_NE(building.style, sim::BuildingStyle::Dorm) << building.name;
    }
    EXPECT_GT(dorms, 0U);
}

// Beds for everyone, and jobs counted as generation counts them: a
// workplace's workspaces, and a shift's worth of staff for every
// `guestsPerWorker` places of a venue in it (a mall's stores, task Z3).
TEST(City, HasRoomForEveryResident) {
    const sim::City city = Generate(11, 250);
    std::uint32_t apartments = 0;
    std::uint32_t jobs = 0;
    for (const sim::Building& building : city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Apartment) {
                apartments += room.capacity;
            } else if (building.kind == sim::BuildingKind::Workplace) {
                const sim::StaffRules* staff = sim::FindStaffRules(room.kind);
                jobs += staff != nullptr ? staff->shifts * std::max<std::uint32_t>(1, room.capacity / staff->guestsPerWorker)
                                         : room.capacity;
            }
        }
    }
    EXPECT_GE(apartments, 250U);
    EXPECT_GE(jobs, 250U);
}

TEST(Venues, OpeningHoursWrapPastMidnight) {
    const sim::VenueRules& bar = *sim::FindVenueRules(sim::RoomKind::Bar);
    EXPECT_TRUE(sim::IsOpen(bar, 23 * 60));
    EXPECT_TRUE(sim::IsOpen(bar, 60));
    EXPECT_FALSE(sim::IsOpen(bar, 12 * 60));
    EXPECT_EQ(sim::MinutesUntilClose(bar, 23 * 60), 4U * 60U);
    const sim::VenueRules& charging =
        *sim::FindVenueRules(sim::RoomKind::ChargingBay);
    EXPECT_TRUE(sim::IsOpen(charging, 4 * 60));
    EXPECT_EQ(sim::FindVenueRules(sim::RoomKind::Apartment), nullptr);
}

TEST(City, BuildingsAreSortedAndFindable) {
    const sim::City city = Generate(5, 100);
    for (std::size_t index = 1; index < city.buildings.size(); ++index) {
        EXPECT_LT(city.buildings[index - 1].id, city.buildings[index].id);
    }
    const sim::Building& last = city.buildings.back();
    EXPECT_EQ(city.FindBuilding(last.id), &last);
    EXPECT_EQ(city.FindBuilding(sim::EntityId{999999}), nullptr);
}

TEST(City, SameSeedGivesSameCity) {
    const sim::City first = Generate(9, 120);
    const sim::City second = Generate(9, 120);
    ASSERT_EQ(first.edges.size(), second.edges.size());
    ASSERT_EQ(first.buildings.size(), second.buildings.size());
    for (std::size_t index = 0; index < first.buildings.size(); ++index) {
        EXPECT_EQ(first.buildings[index].name, second.buildings[index].name);
        EXPECT_EQ(first.buildings[index].entrance,
                  second.buildings[index].entrance);
    }
}

// Every building stands on a street edge (task X, step X4): its frontage
// is set, and its lot - `LotRect` over the frontage's width and depth -
// overlaps no street and no other building's lot, the proof `LandMap::Fits`
// gave where each building was made.
// REQ-166
TEST(CityBuildings, EveryBuildingHasAFrontage) {
    const sim::City city = Generate(1, 2000);
    ASSERT_GT(city.buildings.size(), 0U);
    sim::LandMap land(city);
    for (const sim::Building& building : city.buildings) {
        ASSERT_TRUE(building.frontage.IsSet()) << building.name;
        const sim::LandRect lot = sim::LotRect(
            city, building.frontage, building.lotWidth, building.lotDepth);
        EXPECT_TRUE(land.Fits(lot)) << building.name;
        land.Take(lot);
    }
}

// Centrality is measured in metres (task X, step X8a): on a lattice whose
// blocks differ, the middle node by index is not the middle of the city.
// REQ-170
TEST(City, CentralityIsMeasuredInMetres) {
    sim::City city;
    const std::array<std::int32_t, 3> at{0, 100, 400};
    for (std::uint32_t row = 0; row != 3; ++row) {
        for (std::uint32_t column = 0; column != 3; ++column) {
            city.nodes.push_back({.id = sim::NodeId{(row * 3) + column}, .x = at[column], .z = at[row]});
        }
    }
    const double half = 0.5 * std::hypot(400.0, 400.0);
    EXPECT_NEAR(sim::CentralityOf(city, sim::NodeId{4}), 1.0 - (std::hypot(100.0, 100.0) / half), 1e-9);
    EXPECT_NEAR(sim::CentralityOf(city, sim::NodeId{8}), 0.0, 1e-9);
    EXPECT_NEAR(sim::CentralityOf(city, sim::NodeId{0}), 0.0, 1e-9);
}

// A city whose grid has no room for its buildings fails instead of picking
// corners for ever (task X, step X8b).
// REQ-171
TEST(City, ACityTooSmallForItsBuildingsThrows) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(1);
    sim::EntityIdAllocator ids;
    EXPECT_ANY_THROW(static_cast<void>(sim::GenerateCity({.gridSize = 2, .residents = 3000}, random, ids)));
}
