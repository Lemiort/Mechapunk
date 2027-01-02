// Ground-floor units: venue prices following demand, quiet venues closing,
// empty units opening again. The tests of `Units.cpp`, split out of
// `HousingTests.cpp` (task D, step D2c3) so the homes' tests and the
// property market have room in their module.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

// A venue that filled up three times over asks more the next day; one that
// had fewer guests than places asks less.
TEST(Housing, VenuePricesFollowDemand) {
    sim::World start = sim::World::Generate({.seed = 6, .robots = 400});
    start.RunFor(sim::kMinutesPerDay - 1);
    sim::WorldState state = start.State();
    sim::Room* busy = nullptr;
    sim::Room* quiet = nullptr;
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (sim::IsVenue(room.kind)) {
                (busy == nullptr ? busy : quiet) = &room;
                if (quiet != nullptr) {
                    break;
                }
            }
        }
        if (quiet != nullptr) {
            break;
        }
    }
    ASSERT_NE(quiet, nullptr);
    busy->visits = busy->capacity * 4;
    quiet->visits = 0;
    const sim::EntityId busyId = busy->id;
    const sim::EntityId quietId = quiet->id;
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    world->RunFor(1);
    EXPECT_GT(world->Rooms().Find(busyId)->room->pricePercent, 100U);
    EXPECT_LT(world->Rooms().Find(quietId)->room->pricePercent, 100U);
    EXPECT_EQ(world->Rooms().Find(busyId)->room->visits, 0U);
}

namespace {
// A ground-floor venue nobody is in or on the way to, as an index into
// state.city.buildings and its rooms.
std::optional<std::pair<std::size_t, std::size_t>> EmptyVenue(const sim::WorldState& state) {
    std::set<std::uint64_t> busy;
    for (const sim::Robot& robot : state.robots) {
        busy.insert(robot.location.value);
        busy.insert(robot.destination.value);
    }
    for (std::size_t b = 0; b < state.city.buildings.size(); ++b) {
        const auto& rooms = state.city.buildings[b].rooms;
        for (std::size_t r = 0; r < rooms.size(); ++r) {
            // The last clinic and the last wards stay (REQ-369, REQ-370).
            if (sim::IsVenue(rooms[r].kind) && !sim::IsWard(rooms[r].kind) && rooms[r].kind != sim::RoomKind::Clinic && !busy.contains(rooms[r].id.value)) {
                return std::pair{b, r};
            }
        }
    }
    return std::nullopt;
}
}  // namespace

// A venue that has stood quiet for ten nights, its prices cut, closes, and
// its staff are laid off.
TEST(Housing, QuietVenuesClose) {
    sim::World start = sim::World::Generate({.seed = 6, .robots = 400});
    start.RunFor(sim::kMinutesPerDay - 1);
    sim::WorldState state = start.State();
    const auto found = EmptyVenue(state);
    ASSERT_TRUE(found.has_value());
    sim::Room& venue = state.city.buildings[found->first].rooms[found->second];
    venue.pricePercent = 50;
    venue.quietNights = 9;
    venue.visits = 0;
    const sim::EntityId id = venue.id;
    std::vector<sim::EntityId> staff;
    for (const sim::Robot& robot : state.robots) {
        if (robot.workspace == id) {
            staff.push_back(robot.id);
        }
    }
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    world->RunFor(1);
    EXPECT_EQ(world->Rooms().Find(id)->room->kind, sim::RoomKind::VacantStore);
    EXPECT_GT(world->CityVersion(), 0U);
    for (const sim::EntityId robot : staff) {
        EXPECT_NE(world->FindRobot(robot)->workspace, id);
    }
    EXPECT_TRUE(sim::ValidateWorldState(world->State()));
}

// An empty unit opens again, as the kind of venue the city is short of;
// while no police station exists yet and the population can support one
// (stations * 2000 < population), City Hall takes the unit first.
TEST(Housing, EmptyUnitsOpenAsVenuesInDemand) {
    sim::World start = sim::World::Generate({.seed = 6, .robots = 400});
    start.RunFor(sim::kMinutesPerDay - 1);
    sim::WorldState state = start.State();
    const auto found = EmptyVenue(state);
    ASSERT_TRUE(found.has_value());
    sim::Room& unit = state.city.buildings[found->first].rooms[found->second];
    for (sim::Robot& robot : state.robots) {
        if (robot.workspace == unit.id) {
            robot.workspace = {};
            robot.commuteAt = sim::kNoCommute;
        }
    }
    unit.kind = sim::RoomKind::VacantStore;
    // Bars are packed: their prices are high everywhere.
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Bar) {
                room.pricePercent = 150;
            }
        }
    }
    const sim::EntityId id = unit.id;
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    for (int night = 0; night < 60 && world->Rooms().Find(id)->room->kind == sim::RoomKind::VacantStore;
         ++night) {
        world->RunFor(sim::kMinutesPerDay);
    }
    const sim::RoomKind kind = world->Rooms().Find(id)->room->kind;
    // At this city size (400 robots) the station rule fires before any venue
    // opens, so a police station is an expected outcome as well.
    EXPECT_TRUE(sim::IsVenue(kind) || kind == sim::RoomKind::PoliceStation);
    EXPECT_TRUE(sim::ValidateWorldState(world->State()));
}

namespace {
// Guests in each venue or on the way to it, by room id.
std::map<std::uint64_t, std::uint32_t> Guests(const sim::World& world) {
    std::map<std::uint64_t, std::uint32_t> guests;
    for (const sim::Robot& robot : world.State().robots) {
        const sim::EntityId room = robot.activity == sim::RobotActivity::Visiting ? robot.location
                                   : robot.activity == sim::RobotActivity::Walking
                                       ? robot.destination
                                       : sim::EntityId{};
        if (room.IsValid() && world.Rooms().Find(room) &&
            sim::IsVenue(world.Rooms().Find(room)->room->kind) && room != robot.workspace &&
            room != robot.patrol) {
            ++guests[room.value];
        }
    }
    return guests;
}

std::string Written(const sim::World& world) {
    auto json = sim::SerializeWorld(world.State());
    EXPECT_TRUE(json.has_value());
    return std::move(*json);
}
}  // namespace

// Robots that go out in the same minute choose one after another, and each sees
// the places those before it took: no venue is promised to more than it holds.
// REQ-276
TEST(Venues, APlaceTakenIsGoneForTheNextToChoose) {
    sim::World start = sim::World::Generate({.seed = 6, .robots = 1000});
    sim::WorldState state = start.State();
    std::set<std::uint64_t> cramped;
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (sim::IsVenue(room.kind)) {
                room.capacity = 2;
                cramped.insert(room.id.value);
            }
        }
    }
    // Two places are too few for their staff, which is not the matter here.
    for (sim::Robot& robot : state.robots) {
        if (cramped.contains(robot.workspace.value)) {
            robot.workspace = {};
            robot.commuteAt = sim::kNoCommute;
        }
    }
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    std::uint32_t full = 0;
    for (sim::Tick minute = 0; minute != sim::kMinutesPerDay; ++minute) {
        world->Step();
        for (const auto& [venue, guests] : Guests(*world)) {
            ASSERT_LE(guests, 2U) << "venue " << venue << " at minute " << minute;
            full += guests == 2 ? 1 : 0;
        }
    }
    EXPECT_GT(full, 1000U);  // Places were what they competed for.
}

namespace {
// What is kept about venues never shows: from here the city goes on as the one
// just loaded from its save does, which has kept nothing.
void ExpectGoesOnAsLoaded(sim::World& world, sim::Tick minutes) {
    auto fresh = sim::World::FromState(world.State());
    ASSERT_TRUE(fresh.has_value()) << fresh.error();
    world.RunFor(minutes);
    fresh->RunFor(minutes);
    ASSERT_TRUE(Written(world) == Written(*fresh))
        << "they differ at minute " << world.CurrentTick();
}

std::set<std::uint64_t> VenuesOf(const sim::World& world) {
    std::set<std::uint64_t> ids;
    for (const sim::RoomKind kind : sim::VenueKinds()) {
        for (const sim::RoomRef& venue : world.Rooms().RoomsOfKind(kind)) {
            ids.insert(venue.room->id.value);
        }
    }
    return ids;
}
}  // namespace

// REQ-276
TEST(Venues, OutingsFollowVenuesThatOpenAndClose) {
    sim::SimSettings settings;
    settings.venues.closeAfterNights = 1;
    settings.venues.quietPricePercent = 100;
    settings.venues.openUnitPercent = 100;
    settings.venues.inDemandPercent = 100;
    sim::World world = sim::World::Generate({.seed = 6, .robots = 2000, .settings = settings});
    std::uint32_t nightsOfChange = 0;
    for (int day = 0; day != 20 && nightsOfChange != 3; ++day) {
        world.RunFor(sim::kMinutesPerDay - 1 - sim::MinuteOfDay(world.CurrentTick()));
        const auto before = VenuesOf(world);
        world.RunFor(2);
        nightsOfChange += VenuesOf(world) != before ? 1 : 0;
        ExpectGoesOnAsLoaded(world, 20 * 60);
        ASSERT_FALSE(HasFatalFailure());
    }
    EXPECT_EQ(nightsOfChange, 3U);
}

// REQ-276
TEST(Venues, OutingsFollowTheMetroAsItGrows) {
    sim::SimSettings settings;
    settings.city.plannedMetro = 1;
    // As little else as can be changes at night, for that would have the city
    // look anew at its venues, too. In this one a station opens all alone.
    settings.venues.closeAfterNights = 1000;
    settings.venues.openUnitPercent = 0;
    sim::World world = sim::World::Generate({.seed = 4, .robots = 3000, .settings = settings});
    std::size_t stations = world.State().city.stations.size();
    std::uint32_t nightsOfChange = 0;
    for (int day = 0; day != 25 && nightsOfChange != 3; ++day) {
        world.RunFor(sim::kMinutesPerDay - sim::MinuteOfDay(world.CurrentTick()) + 1);
        if (world.State().city.stations.size() != stations) {
            stations = world.State().city.stations.size();
            ++nightsOfChange;
            ExpectGoesOnAsLoaded(world, 20 * 60);
            ASSERT_FALSE(HasFatalFailure());
        }
    }
    EXPECT_EQ(nightsOfChange, 3U);
}

// REQ-276
TEST(Venues, OutingsFollowChangedSettings) {
    // On an upper floor, where the way to a venue depends on the settings.
    sim::WorldState state = sim::World::Generate({.seed = 3, .robots = 1000}).State();
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (sim::IsVenue(room.kind) && building.floors > 1) {
                room.floor = building.floors - 1;
            }
        }
    }
    auto loaded = sim::World::FromState(std::move(state));
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    sim::World& world = *loaded;
    world.RunFor(20 * 60);
    sim::SimSettings settings = world.State().settings;
    settings.nav.indoorSeconds = 300;
    settings.nav.stairFloorsPerMinute = 1;
    world.SetSettings(settings);
    ExpectGoesOnAsLoaded(world, sim::kMinutesPerDay);
}

// A town that lays streets and raises buildings, venues among them.
// REQ-276
TEST(Venues, OutingsFollowATownThatGrows) {
    sim::SimSettings settings = sim::TownSettings();
    settings.city.freePlotsMin = 12;  // Streets soon, not only when land is scarce.
    sim::World world = sim::World::Generate({.seed = 2, .robots = 30, .settings = settings});
    const std::size_t venues = VenuesOf(world).size();
    const std::size_t corners = world.State().city.nodes.size();
    for (int night = 0; night != 15; ++night) {
        world.RunFor((9 * sim::kMinutesPerDay) + 1);
        ExpectGoesOnAsLoaded(world, sim::kMinutesPerDay);
        ASSERT_FALSE(HasFatalFailure());
    }
    EXPECT_GT(VenuesOf(world).size(), venues);
    EXPECT_GT(world.State().city.nodes.size(), corners);
}
