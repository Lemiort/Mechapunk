// The special buildings a growing city raises (sim/src/ConstructionVenues.cpp):
// malls, cinemas and theaters by its size, and workplaces of the special kinds
// when jobs are short.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>

#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

using enum sim::BuildingStyle;

const sim::Building* BuildingOf(const sim::WorldState& state, sim::EntityId id) {
    const auto found = std::ranges::find(state.city.buildings, id, &sim::Building::id);
    return found == state.city.buildings.end() ? nullptr : &*found;
}

std::ptrdiff_t CountOf(const sim::WorldState& state, sim::BuildingStyle style) {
    return std::ranges::count(state.city.buildings, style, &sim::Building::style);
}

std::ptrdiff_t VenueSites(const sim::WorldState& state) {
    return std::ranges::count(state.projects, sim::ProjectReason::VenuesShort, &sim::Project::reason);
}

// A generated city with none of the malls, cinemas and theaters wanted, whose
// jobs never read as short, so that only the rule for venues builds.
sim::SimSettings QuietSettings() {
    sim::SimSettings settings;
    settings.construction.unemploymentPercent = 100;
    settings.construction.marketVacancyPercent = 0;
    settings.construction.freeBedsPercent = 0;
    settings.city.freePlotsMin = 1;
    settings.city.residentsPerMall = 1000000;
    settings.city.residentsPerVenue = 1000000;
    return settings;
}

}  // namespace

// A city asked for one more building of a kind than it has raises it: a site
// with nothing but its office, then a building whose units are the plan's, open
// under firms of their own or empty, one site at a time.
// REQ-256 REQ-320
TEST(ConstructionVenues, ACityShortOfVenuesRaisesThemOneAtATime) {
    auto made = sim::World::Generate({.seed = 3, .robots = 600, .settings = QuietSettings()});
    sim::WorldState start = made.State();
    std::map<sim::BuildingStyle, std::ptrdiff_t> before;
    for (const auto style : {Mall, Cinema, Theater}) {
        before[style] = CountOf(start, style);
    }
    start.settings.city.residentsPerMall = 600 / (before[Mall] + 1);
    start.settings.city.residentsPerVenue = 600 / (before[Cinema] + 1);
    auto world = sim::World::FromState(std::move(start));
    ASSERT_TRUE(world.has_value()) << world.error();
    std::set<std::uint64_t> sites;
    for (int night = 0; night < 25; ++night) {
        world->RunFor(sim::kMinutesPerDay);
        const auto valid = sim::ValidateWorldState(world->State());
        ASSERT_TRUE(valid.has_value()) << "night " << night << ": " << valid.error();
        ASSERT_LE(VenueSites(world->State()), 1) << "night " << night;
        for (const sim::Project& project : world->State().projects) {
            if (project.reason != sim::ProjectReason::VenuesShort) {
                continue;
            }
            sites.insert(project.building.value);
            const sim::Building& site = *BuildingOf(world->State(), project.building);
            ASSERT_EQ(site.rooms.size(), 1U) << site.name;
            EXPECT_EQ(site.rooms.front().kind, sim::RoomKind::SiteOffice) << site.name;
        }
    }
    for (const auto style : {Mall, Cinema, Theater}) {
        EXPECT_GT(CountOf(world->State(), style), before[style]) << sim::StyleName(style);
    }
    ASSERT_GE(sites.size(), 3U);
    std::size_t open = 0;
    for (const std::uint64_t id : sites) {
        const sim::Building& building = *BuildingOf(world->State(), sim::EntityId{id});
        if (sim::IsUnderConstruction(world->State().projects, building.id)) {
            continue;
        }
        const auto hall = sim::HallKindOf(building.style);
        EXPECT_FALSE(building.rooms.empty()) << building.name;
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::VacantStore) {
                continue;
            }
            ++open;
            EXPECT_TRUE(hall ? room.kind == *hall : sim::IsVenue(room.kind)) << building.name << ", " << room.name;
            const auto& firms = world->State().economy.organizations;
            const auto owner = std::ranges::find(firms, room.owner, &sim::Organization::id);
            ASSERT_NE(owner, firms.end()) << room.name;
            EXPECT_EQ(owner->sector, sim::Sector::Venues) << room.name;
        }
    }
    EXPECT_GT(open, 0U) << "nobody opened a hall or a shop";
}

// A mall is too big for a city whose streets are full; the cinema it is short of
// as well goes up all the same.
// REQ-256
TEST(ConstructionVenues, AMallWithoutLandKeepsNoCinemaWaiting) {
    bool seen = false;
    for (std::uint64_t seed = 1; seed <= 12 && !seen; ++seed) {
        sim::SimSettings settings = QuietSettings();
        settings.city.freePlotsMin = 0;  // It never lays another street.
        settings.city.builtFrontagePercent = 90;
        sim::WorldState start = sim::World::Generate({.seed = seed, .robots = 600, .settings = settings}).State();
        start.settings.city.residentsPerMall = 20;
        const std::ptrdiff_t cinemas = CountOf(start, Cinema);
        const std::ptrdiff_t malls = CountOf(start, Mall);
        auto filled = sim::World::FromState(std::move(start));
        ASSERT_TRUE(filled.has_value()) << filled.error();
        // Malls take the land until none fits.
        std::ptrdiff_t count = malls;
        for (int nights = 0; nights < 200; nights += 6) {
            filled->RunFor(6 * sim::kMinutesPerDay);
            if (CountOf(filled->State(), Mall) == count && VenueSites(filled->State()) == 0) {
                break;
            }
            count = CountOf(filled->State(), Mall);
        }
        if (count >= 30 || VenueSites(filled->State()) != 0) {
            continue;
        }
        sim::WorldState full = filled->State();
        full.settings.city.residentsPerVenue = 600 / (cinemas + 1);
        auto world = sim::World::FromState(std::move(full));
        ASSERT_TRUE(world.has_value()) << world.error();
        world->RunFor(sim::kMinutesPerDay);
        seen = CountOf(world->State(), Mall) == count && CountOf(world->State(), Cinema) > cinemas;
    }
    EXPECT_TRUE(seen) << "no cinema beside a mall that did not fit";
}

// As many cinemas as the size asks for are enough, until they are packed.
// REQ-256
TEST(ConstructionVenues, PackedHallsAskForOneMore) {
    for (const bool packed : {false, true}) {
        sim::WorldState state =
            sim::World::Generate({.seed = 3, .robots = 600, .settings = QuietSettings()}).State();
        state.settings.city.residentsPerVenue = 600 / CountOf(state, Cinema);
        for (sim::Building& building : state.city.buildings) {
            for (sim::Room& room : building.rooms) {
                if (sim::IsHallKind(room.kind)) {
                    room.pricePercent = packed && room.kind == sim::RoomKind::Cinema ? 200 : 100;
                }
            }
        }
        const std::ptrdiff_t before = CountOf(state, Cinema);
        auto world = sim::World::FromState(std::move(state));
        ASSERT_TRUE(world.has_value()) << world.error();
        // A full city lays a street for it first.
        world->RunFor(4 * sim::kMinutesPerDay);
        EXPECT_EQ(CountOf(world->State(), Cinema), before + (packed ? 1 : 0)) << (packed ? "packed" : "quiet");
    }
}

// A town short of jobs raises workplaces of every special kind in generation's
// share, four in ten, and each ends with its kind's rooms and hours. A warehouse
// waits until it pays (REQ-330).
// REQ-320
TEST(ConstructionVenues, ATownShortOfJobsRaisesEveryKindOfWorkplace) {
    sim::SimSettings settings;
    settings.city.seedTown = 1;
    settings.city.freePlotsMin = 4;
    // Five jobless nobody hires: jobs always read as short, and no low
    // workplace is rebuilt.
    settings.careers.hirePercent = 0;
    settings.construction.streakNights = 1;
    settings.construction.demolitionCostNight = 1000000;
    settings.city.residentsPerMall = 1000000;
    settings.city.residentsPerVenue = 1000000;
    sim::WorldState state = sim::World::Generate({.seed = 1, .robots = 30, .settings = settings}).State();
    for (std::size_t robot = 0; robot < 5; ++robot) {
        state.robots.at(robot).workspace = {};
        state.robots.at(robot).commuteAt = sim::kNoCommute;
    }
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    const auto specials = {MiniMarket, PoliceStation, Hospital, Factory};
    std::ptrdiff_t workplaces = 0;
    for (int night = 0; night < 60 && workplaces < 14; ++night) {
        world->RunFor(sim::kMinutesPerDay);
        const auto valid = sim::ValidateWorldState(world->State());
        ASSERT_TRUE(valid.has_value()) << "night " << night << ": " << valid.error();
        workplaces = std::ranges::count(world->State().city.buildings, sim::BuildingKind::Workplace,
                                        &sim::Building::kind);
    }
    ASSERT_GE(workplaces, 14);
    std::ptrdiff_t special = 0;
    for (const auto style : specials) {
        EXPECT_GE(CountOf(world->State(), style), 1) << sim::StyleName(style);
        special += CountOf(world->State(), style);
    }
    EXPECT_GE(special * 10, (workplaces - 2) * 4);
    EXPECT_LE(special * 10, (workplaces + 2) * 4);
    EXPECT_EQ(CountOf(world->State(), Warehouse), 0);
    // The sites end, and the hospital works its own hours in its wards.
    world->RunFor(8 * sim::kMinutesPerDay);
    const auto& buildings = world->State().city.buildings;
    const auto hospital = std::ranges::find_if(buildings, [&](const sim::Building& building) {
        return building.style == Hospital && !sim::IsUnderConstruction(world->State().projects, building.id);
    });
    ASSERT_NE(hospital, buildings.end());
    EXPECT_EQ(hospital->shift.startMinute, 6U * 60U);
    EXPECT_EQ(hospital->shift.wage, 140U);
    EXPECT_TRUE(std::ranges::any_of(hospital->rooms, [](const sim::Room& room) {
        return room.kind == sim::RoomKind::Workspace && room.floor > 0;
    }));
}

// A saved site of a cinema goes on as the city it was saved from.
// REQ-256
TEST(ConstructionVenues, ASavedVenueSiteGoesOnTheSame) {
    sim::WorldState start =
        sim::World::Generate({.seed = 5, .robots = 600, .settings = QuietSettings()}).State();
    start.settings.city.residentsPerVenue = 100;
    auto made = sim::World::FromState(std::move(start));
    ASSERT_TRUE(made.has_value()) << made.error();
    sim::World& world = *made;
    world.RunFor(sim::kMinutesPerDay);
    ASSERT_EQ(VenueSites(world.State()), 1);
    const auto json = sim::SerializeWorld(world.State());
    ASSERT_TRUE(json.has_value());
    auto read = sim::DeserializeWorld(*json);
    ASSERT_TRUE(read.has_value()) << read.error();
    auto loaded = sim::World::FromState(std::move(*read));
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    world.RunFor(6 * sim::kMinutesPerDay);
    loaded->RunFor(6 * sim::kMinutesPerDay);
    EXPECT_EQ(*sim::SerializeWorld(world.State()), *sim::SerializeWorld(loaded->State()));
}
