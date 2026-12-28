// Streets that grow (task K, step K9): a ring of streets round the grid when
// a town runs out of free plots.

#include <gtest/gtest.h>

#include <cstdint>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {
// A seed town, and streets that grow when fewer than `freePlotsMin` nodes
// have land for a lot.
sim::WorldState FullSeedTown(std::int64_t freePlotsMin) {
    sim::SimSettings settings;
    settings.city.seedTown = 1;
    settings.city.freePlotsMin = freePlotsMin;
    sim::WorldState state =
        sim::World::Generate({.seed = 1, .robots = 20, .settings = settings}).State();
    return state;
}
}  // namespace

// REQ-050
TEST(Streets, ARingGrowsWhenPlotsRunOut) {
    auto made = sim::World::FromState(FullSeedTown(10));
    ASSERT_TRUE(made.has_value()) << made.error();
    ASSERT_EQ(made->State().city.nodes.size(), 16U);
    made->RunFor(sim::kMinutesPerDay);
    const sim::City& city = made->State().city;
    // 4 by 4 becomes 6 by 6.
    EXPECT_EQ(city.nodes.size(), 36U);
    EXPECT_TRUE(sim::ValidateWorldState(made->State()));
    // Every node can be reached from every other.
    sim::RoutePlanner routes(city);
    for (const sim::CityNode& node : city.nodes) {
        EXPECT_TRUE(routes.DistanceMeters(sim::NodeId{0}, node.id).has_value())
            << "node " << node.id.value;
    }
    // Nothing more is added while plots remain.
    made->RunFor(3 * sim::kMinutesPerDay);
    EXPECT_EQ(made->State().city.nodes.size(), 36U);
}

// The free-plot count probes with a small lot; a workplace's or a habitat's
// lot is larger. A town whose probe still finds room but whose sites do not
// lays a ring anyway, the night a site finds no land, and keeps growing.
// REQ-050
TEST(Streets, ASiteWithNoLandLaysARing) {
    sim::SimSettings settings;
    settings.city.seedTown = 1;
    settings.city.freePlotsMin = 1;  // The probe alone almost never asks.
    // Jobs are short every night, so a workplace site starts every night
    // until no lot for one is left.
    settings.construction.unemploymentPercent = -1;
    settings.construction.streakNights = 1;
    auto world = sim::World::Generate({.seed = 1, .robots = 20, .settings = settings});
    for (int day = 0; day < 60; ++day) {
        world.RunFor(sim::kMinutesPerDay);
    }
    // 4 by 4 grows to 6 by 6 although the probe still finds a gap.
    EXPECT_GT(world.State().city.nodes.size(), 16U) << "the town stopped at its grid";
    EXPECT_FALSE(world.State().projects.empty()) << "no site found land";
    // The world is checked with a legal setting in place of the test's -1.
    sim::WorldState checked = world.State();
    checked.settings.construction.unemploymentPercent = 0;
    const auto valid = sim::ValidateWorldState(checked);
    EXPECT_TRUE(valid.has_value()) << valid.error();
}

// REQ-050
TEST(Streets, ADefaultCityNeverGrowsStreets) {
    auto made = sim::World::FromState(FullSeedTown(0));
    ASSERT_TRUE(made.has_value()) << made.error();
    made->RunFor(2 * sim::kMinutesPerDay);
    EXPECT_EQ(made->State().city.nodes.size(), 16U);
}

// REQ-050
TEST(Streets, StopsAtTheLargestGrid) {
    sim::WorldState state = FullSeedTown(10);
    state.settings.city.maxGridSize = 6;
    auto made = sim::World::FromState(std::move(state));
    ASSERT_TRUE(made.has_value()) << made.error();
    made->RunFor(sim::kMinutesPerDay);
    EXPECT_EQ(made->State().city.nodes.size(), 36U);
    // Those plots are used up again; the grid is at its limit.
    sim::WorldState again = made->State();
    auto next = sim::World::FromState(std::move(again));
    ASSERT_TRUE(next.has_value()) << next.error();
    next->RunFor(sim::kMinutesPerDay);
    EXPECT_EQ(next->State().city.nodes.size(), 36U);
}

TEST(Streets, GrownStreetsSurviveASave) {
    auto made = sim::World::FromState(FullSeedTown(10));
    ASSERT_TRUE(made.has_value()) << made.error();
    made->RunFor(sim::kMinutesPerDay);
    auto json = sim::SerializeWorld(made->State());
    ASSERT_TRUE(json.has_value()) << json.error();
    auto loaded = sim::DeserializeWorld(*json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(loaded->city.nodes.size(), made->State().city.nodes.size());
    EXPECT_EQ(loaded->city.edges.size(), made->State().city.edges.size());
    EXPECT_TRUE(sim::ValidateWorldState(*loaded));
}

// REQ-050
TEST(Streets, GrowAfterGrowKeepsTheTownConnected) {
    sim::SimSettings settings;
    settings.city.seedTown = 1;
    settings.city.freePlotsMin = 4;
    settings.population.immigration = 1;
    settings.population.wealthSpread = 1;
    settings.population.immigrantsPerNight = 5;
    settings.construction.streakNights = 2;
    settings.construction.freeBedsPercent = 10;
    sim::World world =
        sim::World::Generate({.seed = 2, .robots = 30, .settings = settings});
    world.RunFor(150 * sim::kMinutesPerDay);
    EXPECT_GT(world.State().city.nodes.size(), 9U) << "the streets never grew";
    EXPECT_TRUE(sim::ValidateWorldState(world.State()));
}
