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

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/NetworkPlan.hpp"
#include "mechapunk/sim/Random.hpp"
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
// The streets of a city of 12 by 12 crossings with a building at some of those
// on the interchange's row or column and nothing else.
constexpr std::uint32_t kAxis = 12;
struct CentreAxis {
    sim::City city;
    std::vector<sim::NodeId> nodes;  // In order along it.
    std::size_t middle{};            // Where the interchange is.
};
CentreAxis AxisOfCentre(bool alongX) {
    sim::CityParams params{.gridSize = kAxis, .residents = 300};
    params.city.plannedMetro = 1;
    sim::Pcg32 random = sim::Pcg32::FromSeed(1);
    sim::EntityIdAllocator ids;
    CentreAxis axis{.city = sim::GenerateCity(params, random, ids)};
    const sim::NodeId interchange = axis.city.centre->interchange;
    const std::uint32_t step = alongX ? 1 : kAxis;
    const std::uint32_t first = alongX ? interchange.value / kAxis * kAxis : interchange.value % kAxis;
    for (std::uint32_t index = 0; index != kAxis; ++index) {
        axis.nodes.push_back(sim::NodeId{first + (index * step)});
    }
    axis.middle = alongX ? interchange.value % kAxis : interchange.value / kAxis;
    axis.city.buildings.clear();
    // No street of the axis may be missing: this is about the stops.
    for (std::uint32_t index = 0; index + 1 != kAxis; ++index) {
        const sim::CityNode& a = axis.city.nodes[axis.nodes[index].value];
        const sim::CityNode& b = axis.city.nodes[axis.nodes[index + 1].value];
        if (std::ranges::none_of(axis.city.edges, [&](const sim::CityEdge& edge) {
                return edge.from == a.id && edge.to == b.id;
            })) {
            axis.city.edges.push_back({a.id, b.id, static_cast<std::uint32_t>((b.x - a.x) + (b.z - a.z))});
        }
    }
    return axis;
}
void Build(CentreAxis& axis, std::size_t from, std::size_t to) {
    axis.city.buildings.clear();
    for (std::size_t index = from; index <= to; ++index) {
        sim::Building building;
        building.id = sim::EntityId{static_cast<std::uint32_t>(90000 + index)};
        building.entrance = axis.nodes[index];
        axis.city.buildings.push_back(std::move(building));
    }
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

// A line past the interchange below the centre stops there and ends beyond it
// on both sides, never at a crossing between the ramps; the spacing is counted
// outward from it.
// REQ-314
TEST(TransitGrowth, ALineUnderTheCentreStopsAtTheInterchange) {
    for (const bool alongX : {true, false}) {
        CentreAxis axis = AxisOfCentre(alongX);
        Build(axis, 0, kAxis - 1);
        const std::vector<sim::Commute> commutes{{.home = axis.nodes[0], .work = axis.nodes[kAxis - 1], .robots = 1000}};
        const auto step = sim::PlanNetwork(axis.city, commutes, sim::MetroSettings{});
        ASSERT_TRUE(step.has_value());
        const sim::NodeId interchange = axis.city.centre->interchange;
        ASSERT_TRUE(std::ranges::contains(step->stops, interchange));
        EXPECT_NE(step->stops.front(), interchange);
        EXPECT_NE(step->stops.back(), interchange);
        for (const sim::NodeId stop : step->stops) {
            EXPECT_FALSE(sim::NoStationAt(axis.city, stop));
        }
        if (alongX) {
            EXPECT_FALSE(std::ranges::contains(step->stops, axis.nodes[axis.middle - 1])) << "190 m is too near";
        }
    }
}

// The column 190 m west of the square has a station only when the line would
// have none on that side; and a line that cannot run on past the interchange
// is not built to it.
// REQ-314
TEST(TransitGrowth, TheNearColumnWestIsTheLastResort) {
    CentreAxis axis = AxisOfCentre(true);
    const std::size_t west = axis.middle - 1;
    Build(axis, west, kAxis - 1);
    const std::vector<sim::Commute> commutes{{.home = axis.nodes[west], .work = axis.nodes[kAxis - 1], .robots = 1000}};
    const auto step = sim::PlanNetwork(axis.city, commutes, sim::MetroSettings{});
    ASSERT_TRUE(step.has_value());
    EXPECT_EQ(step->stops.front(), axis.nodes[west]);
    EXPECT_EQ(step->stops[1], axis.city.centre->interchange);

    Build(axis, 0, axis.middle + 1);
    const std::vector<sim::Commute> westOnly{{.home = axis.nodes[0], .work = axis.nodes[axis.middle], .robots = 1000}};
    const auto stub = sim::PlanNetwork(axis.city, westOnly, sim::MetroSettings{});
    ASSERT_TRUE(stub.has_value());
    EXPECT_FALSE(std::ranges::contains(stub->stops, axis.city.centre->interchange));
    EXPECT_FALSE(std::ranges::contains(stub->stops, axis.nodes[axis.middle + 1]));

    // With a spacing no crossing west reaches, the farther end is taken first.
    const std::size_t two = axis.middle - 2;
    Build(axis, two, kAxis - 1);
    std::erase_if(axis.city.edges, [&](const sim::CityEdge& edge) {
        return edge.from == axis.nodes[two - 1] || edge.to == axis.nodes[two - 1];  // The streets end there.
    });
    sim::MetroSettings wide;
    wide.stationSpacingMeters = 480;
    wide.lineSpacingMeters = 480;
    const std::vector<sim::Commute> far{{.home = axis.nodes[two], .work = axis.nodes[kAxis - 1], .robots = 1000}};
    const auto spread = sim::PlanNetwork(axis.city, far, wide);
    ASSERT_TRUE(spread.has_value());
    EXPECT_EQ(spread->stops.front(), axis.nodes[two]);
    EXPECT_EQ(spread->stops[1], axis.city.centre->interchange);
}

// An extension runs through below the centre in one go.
// REQ-314
TEST(TransitGrowth, AnExtensionDoesNotEndAtTheInterchange) {
    for (const bool alongX : {true, false}) {
        CentreAxis axis = AxisOfCentre(alongX);
        const std::size_t back = axis.middle - (alongX ? 1 : 2);
        for (const std::size_t place : {std::size_t{0}, back}) {
            axis.city.stations.push_back({.node = axis.nodes[place], .name = "S"});
        }
        sim::OpenLine(axis.city, {axis.nodes.begin(), axis.nodes.begin() + static_cast<std::ptrdiff_t>(back) + 1}, 0, 1);
        Build(axis, 0, kAxis - 1);
        const std::vector<sim::Commute> commutes{
            {.home = axis.nodes[0], .work = axis.nodes[axis.middle], .robots = 1000}};
        const auto step = sim::PlanNetwork(axis.city, commutes, sim::MetroSettings{});
        ASSERT_TRUE(step.has_value()) << alongX;
        ASSERT_TRUE(step->extend);
        EXPECT_EQ(step->stops.front(), axis.city.centre->interchange);
        ASSERT_GE(step->stops.size(), 2U);
        // Laid stop by stop, as a town does, it is track a save loads.
        sim::NodeId from = step->path.front();
        for (const sim::NodeId stop : step->stops) {
            axis.city.stations.push_back({.node = stop, .name = "S"});
            const auto a = std::ranges::find(step->path, from);
            const auto b = std::ranges::find(step->path, stop);
            sim::ExtendLine(axis.city, 0, true, {a, b + 1}, static_cast<std::uint32_t>(axis.city.stations.size() - 1));
            const auto valid = sim::ValidateGuideway(axis.city);
            EXPECT_TRUE(valid.has_value()) << valid.error();
            from = stop;
        }
        EXPECT_TRUE(std::ranges::any_of(axis.city.guideway.nodes, [](const sim::TrackPoint& p) { return p.y < 0; }));
        EXPECT_TRUE(axis.city.guideway.crossings.empty());
    }
}

// A line east of the centre with its depot past its last station, extended the
// other way through below the centre: its trains still get out of the depot.
// REQ-314
TEST(TransitGrowth, ADepotBeyondTheTunnelKeepsItsTrack) {
    CentreAxis axis = AxisOfCentre(true);
    sim::City& city = axis.city;
    const std::size_t east = axis.middle + 2;
    for (const std::size_t place : {east, east + 2}) {
        city.stations.push_back({.node = axis.nodes[place], .name = "S"});
    }
    sim::OpenLine(city, {axis.nodes[east], axis.nodes[east + 1], axis.nodes[east + 2]}, 0, 1);
    // On the street after next beyond its last station, well past the tail.
    const sim::CityNode& from = city.nodes[axis.nodes[east + 3].value];
    sim::Building depot;
    depot.id = sim::EntityId{99999};
    depot.name = "Metro Depot 1";
    depot.kind = sim::BuildingKind::Workplace;
    depot.floors = 1;
    depot.entrance = from.id;
    depot.frontage = {.from = from.id, .to = axis.nodes[east + 4], .side = 1, .offset = 20};
    depot.rooms.push_back({.id = sim::EntityId{100000}, .name = "Crew", .kind = sim::RoomKind::CrewRoom, .capacity = 2});
    city.buildings.push_back(depot);
    city.lines[0].depot = depot.id;
    sim::LayDepotTrack(city, 0);
    ASSERT_FALSE(city.lines[0].fromDepot.empty());

    sim::TakeUpDepotTrack(city, 0);
    const std::size_t west = axis.middle - 1;
    for (const std::size_t place : {axis.middle, west}) {
        city.stations.push_back({.node = axis.nodes[place], .name = "S"});
    }
    sim::ExtendLine(city, 0, false, {axis.nodes[east], axis.nodes[east - 1], axis.nodes[axis.middle]}, 2);
    sim::ExtendLine(city, 0, false, {axis.nodes[axis.middle], axis.nodes[west]}, 3);
    sim::LayDepotTrack(city, 0);
    const sim::TransitLine& line = city.lines[0];
    ASSERT_FALSE(line.fromDepot.empty());
    const auto valid = sim::ValidateGuideway(city);
    EXPECT_TRUE(valid.has_value()) << valid.error();
    for (const auto& way : line.fromDepot) {
        bool below = false;
        for (std::size_t move = 0; move != way.size(); ++move) {
            const sim::TrackSegment& segment = city.guideway.segments[way[move].segment];
            below = below || city.guideway.nodes[segment.from.node].y < 0;
            if (move + 1 != way.size()) {
                const sim::TrackSegment& next = city.guideway.segments[way[move + 1].segment];
                EXPECT_EQ(way[move].forward ? segment.to.node : segment.from.node,
                          way[move + 1].forward ? next.from.node : next.to.node);
            }
        }
        EXPECT_TRUE(below) << "out through the tunnel";
    }
}
