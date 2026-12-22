// The floor-demand tests of task S6 (construction), split off
// `ConstructionTests.cpp` to make room for the demolition test (task S7a,
// step S7a): a habitat site's raised floors record the `HomeDemand()` their
// plans were cut with. The raise, the plot and the demolition tests stay in
// `ConstructionTests.cpp`; the helpers the files share - `RunUntilSiteOf`,
// `ProjectBuilding` and `BuildingWithId` - are restated here the way
// `ReadText` is in both fixture test files, so each file stands alone.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

// The city's building with this id.
[[nodiscard]] const sim::Building* BuildingWithId(const sim::WorldState& state,
                                                  sim::EntityId id) {
    for (const sim::Building& building : state.city.buildings) {
        if (building.id == id) {
            return &building;
        }
    }
    return nullptr;
}

// The building a project is raising.
[[nodiscard]] const sim::Building* ProjectBuilding(
    const sim::WorldState& state, const sim::Project& project) {
    return BuildingWithId(state, project.building);
}

// Runs the city a night at a time until a site of `kind` is going up, and says
// whether one ever started: the shortage is read off seven saved days, so a
// site starts only after the seventh night of it. Returns the project, or
// null; the pointer is only good until the city changes again.
[[nodiscard]] const sim::Project* RunUntilSiteOf(sim::World& world, sim::Tick days,
                                                 sim::BuildingKind kind) {
    for (sim::Tick day = 0; day != days; ++day) {
        world.RunFor(sim::kMinutesPerDay);
        const sim::WorldState& state = world.State();
        for (const sim::Project& project : state.projects) {
            const sim::Building* building = ProjectBuilding(state, project);
            // Only a Build project is a site going up: a redevelopment's
            // demolition (S7c) targets a building too, and is no site.
            if (building != nullptr && building->kind == kind &&
                project.kind == sim::ProjectKind::Build) {
                return &project;
            }
        }
    }
    return nullptr;
}

}  // namespace

// REQ-130
TEST(Construction, RaisedFloorsRecordTheDemandTheirPlanRead) {
    // A habitat site's raised floors record the demands their plans were cut
    // with (task S6, step S6a): each night's raise appends the floor and the
    // `HomeDemand()` its `HabitatPlanParams` read that night - the very array
    // the plan was cut with - before a room of the plan is pushed.
    sim::World world = sim::World::Generate({.seed = 5, .robots = 1000});
    const std::uint64_t highestAtStart = world.State().city.buildings.back().id.value;
    const sim::Project* site = RunUntilSiteOf(world, 40, sim::BuildingKind::Habitat);
    ASSERT_TRUE(site != nullptr) << "no habitat site in 40 days";
    const sim::EntityId home = site->building;
    const std::uint32_t nights = site->daysLeft;

    // The ground floor stands without a raise: nothing is recorded yet.
    const sim::Building* standing = BuildingWithId(world.State(), home);
    ASSERT_TRUE(standing != nullptr);
    EXPECT_TRUE(standing->floorDemand.empty()) << "the ground floor was not raised";

    // One night at a time: each raises the floor above the last and records
    // the demand its plan read that night, the list sorted by floor. The
    // demand is read at the midnight raise, before the rooms are pushed; by
    // the end of the day robots have moved and the new homes stand, so the
    // recount drifts - the test asks that a demand was recorded, not that it
    // matches the end-of-day count.
    for (std::uint32_t night = 1; night != nights + 1; ++night) {
        world.RunFor(sim::kMinutesPerDay);
        const sim::Building* building = BuildingWithId(world.State(), home);
        ASSERT_TRUE(building != nullptr);
        ASSERT_EQ(building->floorDemand.size(), night) << "night " << night;
        const sim::FloorDemand& entry = building->floorDemand.back();
        EXPECT_EQ(entry.floor, night) << "the floor raised that night";
        EXPECT_GT(entry.demand[0] + entry.demand[1] + entry.demand[2] + entry.demand[3],
                  0U)
            << "floor " << night << " recorded a demand";
    }

    // The site's nights are up: its Build project is dropped and the building
    // is ordinary, its list still in floor order. A redevelopment's demolition
    // (S7c) may stand on the finished block from that very night - the owner's
    // rule reads the oldest habitat without a project - but the test asks the
    // raise's business: no Build project stands over the block, and the
    // demolition's notice and floors come down in later passes, so the block
    // still stands as it was raised.
    EXPECT_TRUE(std::ranges::none_of(
        world.State().projects, [home](const sim::Project& each) {
            return each.building == home && each.kind == sim::ProjectKind::Build;
        }));
    const sim::Building* raised = BuildingWithId(world.State(), home);
    ASSERT_TRUE(raised != nullptr);
    EXPECT_EQ(raised->floors, nights + 1U);
    ASSERT_EQ(raised->floorDemand.size(), nights);
    for (std::size_t index = 1; index != raised->floorDemand.size(); ++index) {
        EXPECT_LT(raised->floorDemand[index - 1].floor, raised->floorDemand[index].floor)
            << "sorted by floor";
    }

    // The buildings generation made record nothing: only a construction
    // raise records, and a workplace's plan reads no demand.
    for (const sim::Building& building : world.State().city.buildings) {
        if (building.id.value <= highestAtStart) {
            EXPECT_TRUE(building.floorDemand.empty()) << building.name;
        }
    }
}
