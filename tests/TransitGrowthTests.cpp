// A city's metro planned night by night by the time it saves its commuters
// (NetworkPlan.hpp). That a planned city grows a grid of lines is a claim
// about whole cities: tests/functional/MetroGrowthClaims.cpp.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <set>

#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {
sim::SimSettings Town(std::int64_t minBuildings) {
    sim::SimSettings settings;
    settings.city.seedTown = 1;
    settings.city.freePlotsMin = 4;
    settings.population.wealthSpread = 1;
    settings.population.immigration = 1;
    settings.population.immigrantsPerNight = 5;
    settings.construction.streakNights = 2;
    settings.construction.freeBedsPercent = 10;
    settings.metro.minBuildings = minBuildings;
    // Any line that saves a minute: a test town is too small to pay for one.
    settings.metro.minutesPerThousandCredits = 0;
    return settings;
}
sim::SimSettings Planned() {
    sim::SimSettings settings;
    settings.city.plannedMetro = 1;
    return settings;
}

}  // namespace

// A town of today's size is crossed on foot in under ten minutes: no line
// saves its commuters enough to be worth building, so it walks.
TEST(TransitGrowth, ASmallTownWalks) {
    sim::World world = sim::World::Generate({.seed = 2, .robots = 30, .settings = sim::TownSettings()});
    world.RunFor(60 * sim::kMinutesPerDay);
    EXPECT_TRUE(world.State().city.stations.empty());
}

TEST(TransitGrowth, AFullCityAndADefaultTownOpenNone) {
    sim::World world = sim::World::Generate({.seed = 1, .robots = 30, .settings = Town(0)});
    world.RunFor(100 * sim::kMinutesPerDay);
    EXPECT_TRUE(world.State().city.stations.empty());
}

// The same city with the bar set out of reach builds nothing: the planner
// builds only what saves enough for what it costs.
TEST(TransitGrowth, NothingIsBuiltThatSavesTooLittle) {
    sim::SimSettings settings = Planned();
    settings.metro.minutesPerThousandCredits = 1000000;
    sim::World world = sim::World::Generate({.seed = 1, .robots = 3000, .settings = settings});
    world.RunFor(3 * sim::kMinutesPerDay);
    EXPECT_TRUE(world.State().city.stations.empty());
}

// Every midnight extension lengthens a line's cycle, so the timetable rebuilt
// then runs fewer trips a day: a ride booked under the old one can name a run
// the new one does not. This town orphans one on day 186; RefreshTransit repairs it.
TEST(TransitGrowth, AMidnightExtensionRepairsTheRideBookedUnderneathIt) {
    sim::World world = sim::World::Generate({.seed = 1, .robots = 30, .settings = Town(6)});
    for (int day = 1; day <= 200; ++day) {
        world.RunFor(sim::kMinutesPerDay);
        const auto valid = sim::ValidateWorldState(world.State());
        ASSERT_TRUE(valid.has_value()) << "day " << day << ": " << valid.error();
    }
}
