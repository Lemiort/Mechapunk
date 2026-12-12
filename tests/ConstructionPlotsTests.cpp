// The plot tests of task D (construction), split off `ConstructionTests.cpp`
// to make room (task S7a, step S7a): `World::ReviewConstruction`
// (sim/src/Construction.cpp) raises a site on the free plot nearest the
// middle of the grid, the way generation lists the plots. The raise, the
// demand and the demolition tests stay in `ConstructionTests.cpp`; the
// helpers the two files share - `JobsTakenState`, `RunUntilSiteOf`,
// `ProjectBuilding` and `BuildingWithId` - are restated here the way
// `ReadText` is in both fixture test files, so each file stands alone.

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <unordered_set>

#include "mechapunk/sim/Careers.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

// A city whose jobs are gone: every workspace nobody is in or on the way to is
// removed, and its workers are laid off as `CloseUnit` (Units.cpp) does it -
// no workplace, junior, no performance, no commute planned - so they stay out
// of work night after night instead of being rehired the same midnight.
// Validation accepts it: no robot lives in, works in or is on its way to a
// room that was removed.
[[nodiscard]] sim::WorldState JobsTakenState(std::uint64_t seed, std::uint32_t robots) {
    sim::WorldState state = sim::World::Generate({.seed = seed, .robots = robots}).State();
    std::unordered_set<std::uint64_t> busy;
    for (const sim::Robot& robot : state.robots) {
        busy.insert(robot.location.value);
        busy.insert(robot.destination.value);
    }
    std::unordered_set<std::uint64_t> gone;
    for (sim::Building& building : state.city.buildings) {
        std::erase_if(building.rooms,
                      [&busy, &gone](const sim::Room& room) {
                          if (room.kind != sim::RoomKind::Workspace ||
                              busy.contains(room.id.value)) {
                              return false;
                          }
                          gone.insert(room.id.value);
                          return true;
                      });
    }
    for (sim::Robot& robot : state.robots) {
        if (!gone.contains(robot.workspace.value)) {
            continue;
        }
        robot.workspace = sim::EntityId{};
        robot.jobLevel = 0;
        robot.performance = 0;
        robot.commuteAt = sim::kNoCommute;
        if (robot.activity == sim::RobotActivity::Working) {
            // The room it stood in is gone: it is home instead.
            robot.activity = sim::RobotActivity::Resting;
            robot.location = robot.apartment;
        }
    }
    return state;
}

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
            if (building != nullptr && building->kind == kind) {
                return &project;
            }
        }
    }
    return nullptr;
}

// The plot nearest the middle of the grid, the way Construction.cpp picks
// one: the mean of the node coordinates, and the saved order of the plots
// breaks a tie.
[[nodiscard]] sim::NodeId MiddlePlot(const sim::WorldState& state, sim::BuildingKind kind) {
    // The free plot nearest the middle on the side zoning gives the kind, as
    // `ReviewConstruction` picks it.
    const sim::Zoning zoning = sim::ZoningOf(state.city);
    std::optional<sim::NodeId> best;
    std::int64_t bestDistance = 0;
    for (const bool keepOut : {state.settings.construction.zoning != 0, false}) {
        for (const sim::CityLot& lot : state.city.lots) {
            const sim::CityNode& node = state.city.nodes[lot.node.value];
            if (keepOut && !zoning.Allows(kind, node)) {
                continue;
            }
            const std::int64_t distance = zoning.DistanceSquared(node);
            if (!best.has_value() || distance < bestDistance) {
                best = lot.node;
                bestDistance = distance;
            }
        }
        if (best.has_value()) {
            break;
        }
    }
    return best.value_or(sim::NodeId{0});
}

}  // namespace

TEST(Construction, ASiteTakesTheFreePlotNearestTheMiddle) {
    auto made = sim::World::FromState(JobsTakenState(5, 1000));
    ASSERT_TRUE(made.has_value()) << made.error();
    const sim::NodeId middle = MiddlePlot(made->State(), sim::BuildingKind::Workplace);
    const std::uint64_t highestBuilding = made->State().city.buildings.back().id.value;
    const std::size_t plots = made->State().city.lots.size();
    const std::size_t buildings = made->State().city.buildings.size();

    ASSERT_TRUE(RunUntilSiteOf(*made, 20, sim::BuildingKind::Workplace) != nullptr);
    const sim::WorldState& after = made->State();
    EXPECT_GT(after.city.buildings.size(), buildings);
    EXPECT_EQ(after.city.lots.size(), plots - (after.city.buildings.size() - buildings))
        << "every new building consumes one plot";

    int raised = 0;
    for (const sim::Building& building : after.city.buildings) {
        if (building.id.value <= highestBuilding) {
            continue;
        }
        ++raised;
        EXPECT_EQ(building.floors, 1U) << "the building stands from the first night";
        ASSERT_EQ(building.rooms.size(), 1U) << "its ground floor is the site office";
        EXPECT_EQ(building.rooms.front().kind, sim::RoomKind::SiteOffice);
    }
    EXPECT_GT(raised, 0);

    // The first new building of the middle node's lowest free corner.
    bool onMiddle = false;
    for (const sim::Building& building : after.city.buildings) {
        onMiddle = onMiddle || (building.id.value > highestBuilding && building.entrance == middle);
    }
    EXPECT_TRUE(onMiddle) << "the site nearest the middle of the grid";

    // A plot a building already stands on would be refused on the next load.
    EXPECT_TRUE(sim::ValidateWorldState(after).has_value())
        << sim::ValidateWorldState(after).error();
}

// Every site stands on free land (task X, step X5a): a building site's frontage
// is set - `startSite` gives it one from `FindFrontage` over a `LandMap` of the
// city, taking every standing building's lot - and the city validates after ten
// days of a 2000 robot town raising sites.
TEST(ConstructionPlots, SitesStandOnFreeLand) {
    auto made = sim::World::FromState(JobsTakenState(1, 2000));
    ASSERT_TRUE(made.has_value()) << made.error();
    sim::World& world = *made;
    for (sim::Tick day = 0; day != 10; ++day) {
        world.RunFor(sim::kMinutesPerDay);
    }
    const sim::WorldState& state = world.State();
    int sites = 0;
    for (const sim::Project& project : state.projects) {
        // Only a Build project is a site going up: a redevelopment's
        // demolition (S7c) targets a building too, and is no site.
        if (project.kind != sim::ProjectKind::Build) {
            continue;
        }
        const sim::Building* building = BuildingWithId(state, project.building);
        ASSERT_TRUE(building != nullptr);
        ++sites;
        EXPECT_TRUE(building->frontage.IsSet())
            << "the site at " << project.building.value << " has a frontage";
    }
    EXPECT_GT(sites, 0) << "a 2000 robot town raises sites within ten days";
    EXPECT_TRUE(sim::ValidateWorldState(state).has_value())
        << sim::ValidateWorldState(state).error();
}
