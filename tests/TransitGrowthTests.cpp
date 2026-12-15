// A city's metro planned night by night by the time it saves its commuters
// (NetworkPlan.hpp). That a planned city grows a grid of lines is a claim
// about whole cities: tests/functional/MetroGrowthClaims.cpp.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <set>

#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/TrackLaying.hpp"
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

// A straight arriving at a line's end station runs past several street blocks
// (task AA1): ArrivesFrom reads the segment's span on the street, not its
// midpoint, which lies blocks away once the segment outlasts the block at the
// station. The hand-built city: an uneven north-south row with nodes at
// z = 0, 300, 500 and 700 m, a line from the first station to the third, its
// track one straight beside the row, offset 1800 mm - a southbound train's
// right - running from beside the first node to beside the third.
TEST(TransitGrowth, AStraightSpanningSeveralBlocksArrives) {
    sim::City city;
    const sim::NodeId a{0}, b{1}, c{2}, d{3};
    city.nodes.push_back({a, 0, 0});
    city.nodes.push_back({b, 0, 300});
    city.nodes.push_back({c, 0, 500});
    city.nodes.push_back({d, 0, 700});
    city.edges.push_back({a, b, 300});
    city.edges.push_back({b, c, 200});
    city.edges.push_back({c, d, 200});
    city.stations.push_back({.node = a, .name = "North"});
    city.stations.push_back({.node = c, .name = "South"});

    sim::Guideway guideway;
    guideway.nodes.push_back({-sim::kTrackOffsetMm, sim::kLevelDeckMm[0], 0});
    guideway.nodes.push_back({-sim::kTrackOffsetMm, sim::kLevelDeckMm[0], 500000});
    guideway.segments.push_back(
        sim::Straight(guideway, {.node = 0, .side = sim::NodeSide::A},
                      {.node = 1, .side = sim::NodeSide::B}));
    city.guideway = std::move(guideway);

    sim::TransitLine line;
    line.stations = {0, 1};
    line.level = 0;
    line.cycle = {{.segment = 0, .forward = true}};
    city.lines.push_back(std::move(line));

    // At the end station (c) the straight spans the 200 m block c-b and runs
    // on past it, its midpoint 250 m away: it arrives from b, not from d on
    // the far side of the station.
    EXPECT_EQ(sim::ArrivesFrom(city, 0, 1, {}), b);
}
