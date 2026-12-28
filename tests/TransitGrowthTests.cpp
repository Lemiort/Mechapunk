// A city's metro planned night by night by the time it saves its commuters
// (NetworkPlan.hpp). That a planned city grows a grid of lines is a claim
// about whole cities: tests/functional/MetroGrowthClaims.cpp.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/NetworkPlan.hpp"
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
// REQ-051
TEST(TransitGrowth, ASmallTownWalks) {
    sim::World world = sim::World::Generate({.seed = 2, .robots = 30, .settings = sim::TownSettings()});
    world.RunFor(60 * sim::kMinutesPerDay);
    EXPECT_TRUE(world.State().city.stations.empty());
}

// REQ-051
TEST(TransitGrowth, AFullCityAndADefaultTownOpenNone) {
    sim::World world = sim::World::Generate({.seed = 1, .robots = 30, .settings = Town(0)});
    world.RunFor(100 * sim::kMinutesPerDay);
    EXPECT_TRUE(world.State().city.stations.empty());
}

// The same city with the bar set out of reach builds nothing: the planner
// builds only what saves enough for what it costs.
// REQ-051
TEST(TransitGrowth, NothingIsBuiltThatSavesTooLittle) {
    sim::SimSettings settings = Planned();
    settings.metro.minutesPerThousandCredits = 1000000;
    sim::World world = sim::World::Generate({.seed = 1, .robots = 3000, .settings = settings});
    world.RunFor(3 * sim::kMinutesPerDay);
    EXPECT_TRUE(world.State().city.stations.empty());
}

// REQ-304: `metro.minBuildings` speaks of what the town built itself: City Hall,
// there from the first day, does not bring the metro nearer.
TEST(TransitGrowth, CityHallDoesNotCountForTheFirstLine) {
    sim::World world = sim::World::Generate({.seed = 1, .robots = 30, .settings = Town(1)});
    // To just before midnight, when the metro is reviewed.
    world.RunFor(sim::kMinutesPerDay - sim::MinuteOfDay(world.State().tick) - 5);
    sim::WorldState eve = world.State();
    for (int day = 0; day < 200 && world.State().city.stations.empty(); ++day) {
        eve = world.State();
        world.RunFor(sim::kMinutesPerDay);
    }
    ASSERT_FALSE(world.State().city.stations.empty()) << "the town never opened a line";
    ASSERT_TRUE(eve.city.centre && eve.city.FindBuilding(eve.city.centre->cityHall) != nullptr);
    const auto opens = [&](std::size_t minBuildings) {
        sim::WorldState state = eve;
        state.settings.metro.minBuildings = static_cast<std::int64_t>(minBuildings);
        auto night = sim::World::FromState(std::move(state));
        EXPECT_TRUE(night.has_value());
        night->RunFor(10);
        return !night->State().city.stations.empty();
    };
    const std::size_t built = sim::BuildingsButCivic(eve.city);
    EXPECT_TRUE(opens(built));
    EXPECT_FALSE(opens(built + 1));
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
// REQ-190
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

// The walk from a line's end steps to the next node on the axis, however far
// on it stands (task AA2): street edges run 90-230 m, so the next node is
// rarely exactly one block on, and a walk that looks for the node exactly one
// block on stops at once. The hand-built city: a row of three nodes with
// blocks of 143 m and 300 m, a line from the first to the second, its track
// one straight beside the row, a building at the third and a commute along
// the row. The walk steps the 300 m block to the third node; a walk that
// steps exactly one block looks for a node 143 m on and finds none.
// REQ-191
TEST(TransitGrowth, AnExtensionStepsTheBlockLongerThanTheShortestStreet) {
    sim::City city;
    const sim::NodeId a{0}, b{1}, c{2};
    city.nodes.push_back({a, 0, 0});
    city.nodes.push_back({b, 143, 0});
    city.nodes.push_back({c, 443, 0});
    city.edges.push_back({a, b, 143});
    city.edges.push_back({b, c, 300});
    city.stations.push_back({.node = a, .name = "West"});
    city.stations.push_back({.node = b, .name = "East"});
    sim::Building building;
    building.id = sim::EntityId{1};
    building.entrance = c;
    city.buildings.push_back(std::move(building));

    sim::Guideway guideway;
    guideway.nodes.push_back({0, sim::kLevelDeckMm[0], -sim::kTrackOffsetMm});
    guideway.nodes.push_back({143000, sim::kLevelDeckMm[0], -sim::kTrackOffsetMm});
    guideway.segments.push_back(
        sim::Straight(guideway, {.node = 0, .side = sim::NodeSide::A},
                      {.node = 1, .side = sim::NodeSide::B}));
    city.guideway = std::move(guideway);

    sim::TransitLine line;
    line.stations = {0, 1};
    line.level = 0;
    line.cycle = {{.segment = 0, .forward = true}};
    city.lines.push_back(std::move(line));

    // The commute rides from the first station to the third once the line
    // extends past the 300 m block; the default bar (2 minutes a day per
    // thousand credits) the 2500-credit step clears.
    const std::vector<sim::Commute> commutes{{.home = a, .work = c, .robots = 10}};
    const sim::MetroSettings settings;
    const std::optional<sim::NetworkStep> step = sim::PlanNetwork(city, commutes, settings);
    ASSERT_TRUE(step.has_value());
    EXPECT_TRUE(step->extend);
    EXPECT_EQ(step->line, 0U);
    EXPECT_TRUE(step->atEnd);
    ASSERT_EQ(step->path.size(), 2U);
    EXPECT_EQ(step->path[0].value, b.value);
    EXPECT_EQ(step->path[1].value, c.value);
    ASSERT_EQ(step->stops.size(), 1U);
    EXPECT_EQ(step->stops[0].value, c.value);
}

// New lines leave the lattice (task AA3): every row and column is an axis,
// and stops stand at every node `spacing` metres or so from the one before,
// not only at lattice points. The hand-built city: a row at z = 5 - no
// lattice coordinate but 0 - with blocks of 100, 240, 100 and 240 m, so the
// shortest street sets `block` at 100 and the spacing at 200 m; a building at
// every node and a commute along the row. The line runs the whole row and
// stops at the first, middle and last node - stops every spacing metres or
// so, not only at its ends.
// REQ-192
TEST(TransitGrowth, ANewLineRunsAlongAnAxisOutsideTheLattice) {
    sim::City city;
    const sim::NodeId a{0}, b{1}, c{2}, d{3}, e{4};
    city.nodes.push_back({a, 0, 5});
    city.nodes.push_back({b, 100, 5});
    city.nodes.push_back({c, 340, 5});
    city.nodes.push_back({d, 440, 5});
    city.nodes.push_back({e, 680, 5});
    city.edges.push_back({a, b, 100});
    city.edges.push_back({b, c, 240});
    city.edges.push_back({c, d, 100});
    city.edges.push_back({d, e, 240});
    std::uint32_t id = 1;
    for (const sim::NodeId node : {a, b, c, d, e}) {
        sim::Building building;
        building.id = sim::EntityId{id++};
        building.entrance = node;
        city.buildings.push_back(std::move(building));
    }

    const std::vector<sim::Commute> commutes{{.home = a, .work = e, .robots = 10}};
    const sim::MetroSettings settings;
    const std::optional<sim::NetworkStep> step = sim::PlanNetwork(city, commutes, settings);
    ASSERT_TRUE(step.has_value());
    EXPECT_FALSE(step->extend);
    ASSERT_EQ(step->path.size(), 5U);
    EXPECT_EQ(step->path[0].value, a.value);
    EXPECT_EQ(step->path[4].value, e.value);
    // Stops every 200 m or so along the row: a, c and e, the nodes 100 m
    // short of a stop left out.
    ASSERT_EQ(step->stops.size(), 3U);
    EXPECT_EQ(step->stops[0].value, a.value);
    EXPECT_EQ(step->stops[1].value, c.value);
    EXPECT_EQ(step->stops[2].value, e.value);
}

// A new line may not cross a line of the other direction where that line has
// no station (task AA4): its track would cross without a transfer there, and
// the grid claim (MetroGrowthClaims.cpp) holds every crossing within both
// station spans to be a station of both. The hand-built city: a row at
// z = 200 with stations at its ends x = 0 and x = 500, and a column at x = 200
// running from z = 0 to z = 500 through the row. The column would cross the
// row at (200, 200), where the row has no station, so the planner proposes
// nothing across it.
// REQ-193
TEST(TransitGrowth, ANewLineDoesNotCrossWhereTheOtherLineHasNoStation) {
    sim::City city;
    const sim::NodeId a{0}, b{1}, c{2}, d{3}, e{4};
    city.nodes.push_back({a, 0, 200});
    city.nodes.push_back({b, 200, 200});
    city.nodes.push_back({c, 500, 200});
    city.nodes.push_back({d, 200, 0});
    city.nodes.push_back({e, 200, 500});
    city.edges.push_back({a, b, 200});
    city.edges.push_back({b, c, 300});
    city.edges.push_back({d, b, 200});
    city.edges.push_back({b, e, 300});
    // Buildings at the column's nodes only: the row's ends stand without one,
    // so the row's own axis is no candidate and the column is the only one.
    std::uint32_t id = 1;
    for (const sim::NodeId node : {d, b, e}) {
        sim::Building building;
        building.id = sim::EntityId{id++};
        building.entrance = node;
        city.buildings.push_back(std::move(building));
    }
    // The existing row: a station at each end, none at the crossing node b.
    city.stations.push_back({.node = a, .name = "West"});
    city.stations.push_back({.node = c, .name = "East"});
    sim::TransitLine line;
    line.stations = {0, 1};
    line.level = 0;
    city.lines.push_back(std::move(line));

    const std::vector<sim::Commute> commutes{{.home = d, .work = e, .robots = 10}};
    const sim::MetroSettings settings;
    EXPECT_FALSE(sim::PlanNetwork(city, commutes, settings).has_value());
}

// The same column crossing the row where the row has a station (task AA4):
// the crossing is a transfer, PlaceStops already sets a stop at the station's
// node, so the planner proposes the line and stops there - the gate does not
// block a crossing that is a station of both.
// REQ-193
TEST(TransitGrowth, ANewLineCrossesAtAStationAndStopsThere) {
    sim::City city;
    const sim::NodeId a{0}, b{1}, c{2}, d{3}, e{4};
    city.nodes.push_back({a, 0, 200});
    city.nodes.push_back({b, 200, 200});
    city.nodes.push_back({c, 500, 200});
    city.nodes.push_back({d, 200, 0});
    city.nodes.push_back({e, 200, 500});
    city.edges.push_back({a, b, 200});
    city.edges.push_back({b, c, 300});
    city.edges.push_back({d, b, 200});
    city.edges.push_back({b, e, 300});
    std::uint32_t id = 1;
    for (const sim::NodeId node : {d, b, e}) {
        sim::Building building;
        building.id = sim::EntityId{id++};
        building.entrance = node;
        city.buildings.push_back(std::move(building));
    }
    // The existing row: a station at the crossing node b as well as its ends.
    city.stations.push_back({.node = a, .name = "West"});
    city.stations.push_back({.node = b, .name = "Middle"});
    city.stations.push_back({.node = c, .name = "East"});
    sim::TransitLine line;
    line.stations = {0, 1, 2};
    line.level = 0;
    city.lines.push_back(std::move(line));

    const std::vector<sim::Commute> commutes{{.home = d, .work = e, .robots = 10}};
    const sim::MetroSettings settings;
    const std::optional<sim::NetworkStep> step = sim::PlanNetwork(city, commutes, settings);
    ASSERT_TRUE(step.has_value());
    EXPECT_FALSE(step->extend);
    ASSERT_EQ(step->path.size(), 3U);
    EXPECT_EQ(step->path[0].value, d.value);
    EXPECT_EQ(step->path[1].value, b.value);
    EXPECT_EQ(step->path[2].value, e.value);
    // Stops at the column's ends and at the crossing station b.
    ASSERT_EQ(step->stops.size(), 3U);
    EXPECT_EQ(step->stops[0].value, d.value);
    EXPECT_EQ(step->stops[1].value, b.value);
    EXPECT_EQ(step->stops[2].value, e.value);
}
