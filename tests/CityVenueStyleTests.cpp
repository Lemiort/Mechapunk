// The venue workplaces (task S8b): a mall, a mini-market, a precinct, a
// hospital, a warehouse and a factory stand in the lab's style of their own
// type, at the floors and the lot that style's rules give, and their rooms
// are the plan's workspaces.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <map>
#include <string>

#include "mechapunk/sim/Careers.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

namespace sim = mechapunk::sim;

namespace {

bool IsVenueStyle(sim::BuildingStyle style) {
    using enum sim::BuildingStyle;
    return style == Mall || style == MiniMarket || style == PoliceStation || style == Hospital ||
           style == Warehouse || style == Factory;
}

sim::City Generate(std::uint64_t seed, std::uint32_t residents) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity({.residents = residents}, random, ids);
}

}  // namespace

// Over a few seeds every venue style stands at least once; each venue stands
// as a workplace whose rooms are all workspaces (a mall's are its shops,
// task Z, step Z3), at its style's least lot
// (the style's own most for a style that fits the corner), at the lab's
// floors, and the city's save reads back.
// REQ-148 REQ-149
TEST(CityVenues, EveryVenueStyleStandsOnTheLabsLot) {
    std::map<sim::BuildingStyle, std::uint32_t> seen;
    for (const std::uint64_t seed : {1ULL, 7ULL, 33ULL, 90ULL}) {
        const sim::City city = Generate(seed, 3000);
        for (const sim::Building& building : city.buildings) {
            if (!IsVenueStyle(building.style)) {
                continue;
            }
            ++seen[building.style];
            const std::string where = building.name + " (seed " + std::to_string(seed) + ")";
            EXPECT_EQ(building.kind, sim::BuildingKind::Workplace) << where;
            const mechapunk::StyleRules& rules =
                mechapunk::RulesOf(mechapunk::PlanStyleOf(building));
            EXPECT_GE(building.lotWidth, static_cast<std::uint32_t>(rules.minWidth)) << where;
            EXPECT_GE(building.lotDepth, static_cast<std::uint32_t>(rules.minDepth)) << where;
            EXPECT_LE(building.lotWidth, static_cast<std::uint32_t>(std::max(rules.minWidth, rules.maxWidth)))
                << where;
            EXPECT_LE(building.lotDepth, static_cast<std::uint32_t>(std::max(rules.minDepth, rules.maxDepth)))
                << where;
            EXPECT_GE(building.floors, static_cast<std::uint32_t>(rules.minFloors)) << where;
            EXPECT_LE(building.floors, static_cast<std::uint32_t>(rules.maxFloors)) << where;
            for (const sim::Room& room : building.rooms) {
                // A mall's units are venues (task Z, step Z3).
                if (building.style == sim::BuildingStyle::Mall) {
                    EXPECT_TRUE(sim::IsVenue(room.kind)) << where;
                } else if (building.style != sim::BuildingStyle::Hospital || !sim::IsWard(room.kind)) {
                    EXPECT_EQ(room.kind, sim::RoomKind::Workspace) << where;
                }
            }
        }
    }
    for (const sim::BuildingStyle style :
         {sim::BuildingStyle::Mall, sim::BuildingStyle::MiniMarket,
          sim::BuildingStyle::PoliceStation, sim::BuildingStyle::Hospital,
          sim::BuildingStyle::Warehouse, sim::BuildingStyle::Factory}) {
        EXPECT_GT(seen[style], 0U) << sim::StyleName(style) << " never stands";
    }
}

// A world of venues saves and reads back, which runs the validation of the
// big lots.
// REQ-152
// REQ-153
TEST(CityVenues, ACityWithVenuesRoundTrips) {
    sim::World world = sim::World::Generate({.seed = 7, .robots = 3000});
    const auto json = sim::SerializeWorld(world.State());
    ASSERT_TRUE(json.has_value());
    const auto state = sim::DeserializeWorld(*json);
    ASSERT_TRUE(state.has_value()) << state.error();
    const std::vector<sim::Building>& made = world.State().city.buildings;
    ASSERT_EQ(state->city.buildings.size(), made.size());
    std::uint32_t venues = 0;
    std::uint32_t halls = 0;
    for (std::size_t index = 0; index < made.size(); ++index) {
        const sim::Building& building = state->city.buildings[index];
        // The kind, the style and every room's kind read back as they were.
        EXPECT_EQ(building.kind, made[index].kind) << building.name;
        EXPECT_EQ(building.style, made[index].style) << building.name;
        EXPECT_TRUE(std::ranges::equal(building.rooms, made[index].rooms, {}, &sim::Room::kind, &sim::Room::kind))
            << building.name;
        venues += IsVenueStyle(building.style) ? 1U : 0U;
        halls += building.kind == sim::BuildingKind::Venue ? 1U : 0U;
    }
    EXPECT_GT(venues, 0U);
    EXPECT_GT(halls, 0U);
}

// The cinemas and theaters (task S8c): a venue building of each stands in its
// own style on the lab's lot, with rooms of its kind on floors it has, seated
// within the kind's capacities, and the city has at least one of each.
// REQ-150 REQ-151 REQ-253
TEST(CityVenues, ACinemaAndATheaterStandAsVenueBuildings) {
    std::map<sim::RoomKind, std::uint32_t> buildings;
    for (const std::uint64_t seed : {1ULL, 7ULL, 33ULL}) {
        const sim::City city = Generate(seed, 3000);
        for (const sim::Building& building : city.buildings) {
            if (building.kind != sim::BuildingKind::Venue) {
                continue;
            }
            const bool cinema = building.style == sim::BuildingStyle::Cinema;
            ASSERT_TRUE(cinema || building.style == sim::BuildingStyle::Theater) << building.name;
            const sim::RoomKind kind = cinema ? sim::RoomKind::Cinema : sim::RoomKind::Theater;
            ++buildings[kind];
            const mechapunk::StyleRules& rules =
                mechapunk::RulesOf(mechapunk::PlanStyleOf(building));
            EXPECT_GE(building.lotWidth, static_cast<std::uint32_t>(rules.minWidth)) << building.name;
            EXPECT_GE(building.lotDepth, static_cast<std::uint32_t>(rules.minDepth)) << building.name;
            EXPECT_GE(building.floors, static_cast<std::uint32_t>(rules.minFloors)) << building.name;
            EXPECT_LE(building.floors, static_cast<std::uint32_t>(rules.maxFloors)) << building.name;
            EXPECT_FALSE(building.rooms.empty()) << building.name;
            const sim::VenueRules& venue = *sim::FindVenueRules(kind);
            for (const sim::Room& room : building.rooms) {
                EXPECT_EQ(room.kind, kind) << room.name;
                EXPECT_LT(room.floor, building.floors) << room.name;
                EXPECT_GE(room.capacity, venue.minCapacity) << room.name;
                EXPECT_LE(room.capacity, venue.maxCapacity) << room.name;
            }
        }
    }
    EXPECT_GE(buildings[sim::RoomKind::Cinema], 3U);
    EXPECT_GE(buildings[sim::RoomKind::Theater], 3U);
}

// Robots go to the cinemas and theaters and work shifts in them: a few days
// of a city of 1500 robots see both kinds visited, their staff clock in, and
// no venue holds more guests than it has places.
// REQ-150
TEST(CityVenues, RobotsVisitAndStaffTheVenueBuildings) {
    sim::World world = sim::World::Generate({.seed = 7, .robots = 1500});
    std::map<sim::RoomKind, std::uint64_t> visits;
    std::map<sim::RoomKind, std::uint64_t> clockIns;
    world.SetEventSink([&](const sim::SimEvent& event) {
        if (event.kind != sim::EventKind::ArrivedAtVenue && event.kind != sim::EventKind::ClockedIn) {
            return;
        }
        const auto room = world.Rooms().Find(event.room);
        if (!room || room->building->kind != sim::BuildingKind::Venue) {
            return;
        }
        ++(event.kind == sim::EventKind::ArrivedAtVenue ? visits : clockIns)[room->room->kind];
    });
    std::uint32_t staff = 0;
    for (const sim::Robot& robot : world.State().robots) {
        const auto job = world.Rooms().Find(robot.workspace);
        staff += job && job->building->kind == sim::BuildingKind::Venue ? 1U : 0U;
    }
    EXPECT_GT(staff, 0U);
    for (sim::Tick minute = 0; minute < 4 * sim::kMinutesPerDay; ++minute) {
        world.Step();
        for (const sim::RoomKind kind : {sim::RoomKind::Cinema, sim::RoomKind::Theater}) {
            for (const sim::RoomRef& venue : world.Rooms().RoomsOfKind(kind)) {
                ASSERT_LE(world.GuestsIn(venue.room->id), venue.room->capacity) << venue.room->name;
            }
        }
    }
    for (const sim::RoomKind kind : {sim::RoomKind::Cinema, sim::RoomKind::Theater}) {
        EXPECT_GT(visits[kind], 0U) << sim::FindVenueRules(kind)->label << " nobody visited";
        EXPECT_GT(clockIns[kind], 0U) << sim::FindVenueRules(kind)->label << " nobody worked";
    }
}

// Halls stand only in cinemas and theaters: with every one of them empty, no
// shop unit opens as one, and a hall that opens again is what it was, with the
// seats it had. A mall's empty units open as venues, on any floor.
// Its supermarket opens as a shop again, as big as it was.
// REQ-254 REQ-336
TEST(CityVenues, HallsAndMallUnitsReopenAsWhatTheyWere) {
    // The first city with a mall.
    sim::WorldState state;
    for (std::uint64_t seed = 2; !std::ranges::contains(state.city.buildings, sim::BuildingStyle::Mall, &sim::Building::style); ++seed) {
        ASSERT_LE(seed, 20U);
        state = sim::World::Generate({.seed = seed, .robots = 2000}).State();
    }
    std::map<std::uint64_t, std::uint32_t> seats;
    std::map<std::uint64_t, std::uint32_t> units;
    std::map<std::uint64_t, std::uint32_t> supermarkets;
    for (sim::Robot& robot : state.robots) {
        for (const sim::Building& building : state.city.buildings) {
            const bool emptied = building.kind == sim::BuildingKind::Venue || building.style == sim::BuildingStyle::Mall;
            if (emptied && std::ranges::contains(building.rooms, robot.workspace, &sim::Room::id)) {
                robot.workspace = {};
                robot.commuteAt = sim::kNoCommute;
            }
        }
    }
    for (sim::Building& building : state.city.buildings) {
        const bool hall = building.kind == sim::BuildingKind::Venue;
        if (!hall && building.style != sim::BuildingStyle::Mall) {
            continue;
        }
        for (sim::Room& room : building.rooms) {
            if (room.name.ends_with("Supermarket")) {
                supermarkets[room.id.value] = room.capacity;
            }
            room.kind = sim::RoomKind::VacantStore;
            (hall ? seats : units)[room.id.value] = room.capacity;
        }
    }
    ASSERT_FALSE(seats.empty());
    ASSERT_FALSE(units.empty());
    // A few robots with the capital for a hall, out of the richest purse.
    sim::Organization& rich = *std::ranges::max_element(state.economy.organizations, {}, &sim::Organization::credits);
    ASSERT_GT(rich.credits, 50000);
    for (std::size_t robot = 0; robot < 10; ++robot) {
        state.robots.at(robot).credits += 5000;
        rich.credits -= 5000;
    }
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    world->RunFor(30 * sim::kMinutesPerDay);
    std::uint32_t halls = 0;
    std::uint32_t shopsUpstairs = 0;
    std::uint32_t supermarketsOpen = 0;
    for (const sim::Building& building : world->State().city.buildings) {
        const auto kind = sim::HallKindOf(building.style);
        for (const sim::Room& room : building.rooms) {
            if (sim::IsWard(room.kind)) {
                EXPECT_EQ(building.style, sim::BuildingStyle::Hospital) << room.name << " in " << building.name;
            } else if (sim::IsHallKind(room.kind)) {
                EXPECT_TRUE(kind == room.kind) << room.name << " in " << building.name;
            }
            if (seats.contains(room.id.value) && room.kind != sim::RoomKind::VacantStore) {
                ++halls;
                EXPECT_TRUE(kind == room.kind) << room.name;
                EXPECT_EQ(room.capacity, seats[room.id.value]) << room.name;
            }
            if (units.contains(room.id.value) && room.kind != sim::RoomKind::VacantStore) {
                shopsUpstairs += room.floor > 0 ? 1U : 0U;
                EXPECT_TRUE(sim::IsVenue(room.kind)) << room.name;
            }
            if (supermarkets.contains(room.id.value) && room.kind != sim::RoomKind::VacantStore) {
                EXPECT_EQ(room.kind, sim::RoomKind::Shop) << room.name;
                EXPECT_EQ(room.capacity, supermarkets[room.id.value]) << room.name;
                ++supermarketsOpen;
            }
        }
    }
    EXPECT_GT(halls, 0U);
    EXPECT_GT(shopsUpstairs, 0U);
    EXPECT_GT(supermarketsOpen, 0U);
}
