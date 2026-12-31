// The workplace tests of task D (construction), split off `ConstructionTests.cpp`
// to make room (task S6, step S6a): `World::ReviewConstruction`
// (sim/src/Construction.cpp) raises a workplace when over 5 per cent of the
// robots have been out of work for seven nights, and leaves one alone when
// they have not. The habitat tests stay in `ConstructionTests.cpp`; the
// helpers the two files share - `JobsTakenState`, `RunUntilSiteOf`,
// `BuildingWithId`, `OrganizationWithId`, `HabitatSite` - are restated here the
// way `ReadText` is in both fixture test files, so each file stands alone.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <unordered_set>

#include "LostGoods.hpp"
#include "mechapunk/sim/Careers.hpp"
#include "ConstructionVenues.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace sim = mechapunk::sim;

namespace {

// The share `ReviewConstruction` measures (Construction.cpp), restated here so
// a test says which number it is about: 5 per cent of the robots out of work
// is the line `Units.cpp` already reopens an empty unit at.
constexpr std::int64_t kUnemploymentPercent = 5;

// Per cent of the robots out of work on a saved day.
[[nodiscard]] std::int64_t UnemploymentPercent(const sim::DailyStats& stats) {
    return stats.population > 0 ? stats.unemployed * 100 / stats.population : 0;
}

// The economy's organization with this id.
[[nodiscard]] const sim::Organization* OrganizationWithId(
    const sim::WorldState& state, sim::EntityId id) {
    for (const sim::Organization& organization : state.economy.organizations) {
        if (organization.id == id) {
            return &organization;
        }
    }
    return nullptr;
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
    DropGoodsOfLostRooms(state);
    return state;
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

// The project raising a habitat, if the city has one: the workplace sites
// start on the same night, so the first project is not always a home.
[[nodiscard]] const sim::Project* HabitatSite(const sim::WorldState& state) {
    for (const sim::Project& project : state.projects) {
        const sim::Building* building = ProjectBuilding(state, project);
        if (building != nullptr && building->kind == sim::BuildingKind::Habitat) {
            return &project;
        }
    }
    return nullptr;
}

}  // namespace

// REQ-027
TEST(Construction, JobsShortRaisesAWorkplace) {
    // A city whose workspaces are gone: 76 per cent of its robots are out of
    // work, far over the 5 per cent the rule asks for, so it raises a workplace
    // owned by an industry corporation - and no habitat: the scene asks no
    // homes to stand empty, so its dorm lodgers make homes short never. The
    // first city whose next workplace is due to be a plain one (REQ-320).
    sim::WorldState jobsTaken = JobsTakenState(6, 1000);
    for (std::uint64_t seed = 7; sim::construction::SpecialWorkplaceWanted(jobsTaken, jobsTaken.random).has_value(); ++seed) {
        ASSERT_LE(seed, 30U);
        jobsTaken = JobsTakenState(seed, 1000);
    }
    jobsTaken.settings.construction.marketVacancyPercent = 0;
    auto made = sim::World::FromState(std::move(jobsTaken));
    ASSERT_TRUE(made.has_value()) << made.error();
    const sim::Project* site = RunUntilSiteOf(*made, 20, sim::BuildingKind::Workplace);
    ASSERT_TRUE(site != nullptr) << "no workplace site in 20 days";
    const sim::WorldState& state = made->State();
    const sim::EntityId workplace = site->building;
    const sim::EntityId owner = site->owner;

    const sim::Building* building = BuildingWithId(state, workplace);
    ASSERT_TRUE(building != nullptr);
    EXPECT_EQ(building->kind, sim::BuildingKind::Workplace);
    EXPECT_EQ(site->daysLeft, 4U) << "four floors above the ground floor";
    EXPECT_EQ(site->reason, sim::ProjectReason::JobsShort)
        << "jobs ran short for seven nights";
    EXPECT_EQ(building->floors, 1U);
    ASSERT_EQ(building->rooms.size(), 1U) << "the ground floor is the site office";
    EXPECT_EQ(building->rooms.front().kind, sim::RoomKind::SiteOffice);

    // The jobs belong to a corporation of industry.
    const sim::Organization* employer = OrganizationWithId(state, owner);
    ASSERT_TRUE(employer != nullptr);
    EXPECT_EQ(employer->sector, sim::Sector::Industry);
    EXPECT_EQ(employer->kind, sim::OrganizationKind::Corporation);
    EXPECT_TRUE(HabitatSite(state) == nullptr) << "homes are not short here";

    // The seven nights the rule looked at are all over the share.
    ASSERT_GE(state.history.size(), 7U);
    for (std::size_t day = state.history.size() - 7; day != state.history.size(); ++day) {
        EXPECT_GE(UnemploymentPercent(state.history[day]), kUnemploymentPercent + 10)
            << "day " << state.history[day].day;
    }

    // One night more: the floor above the ground floor is workspaces of the
    // site's owner. Restated 2026-12-09 (S5c): the old expectation was two
    // rooms of the plate's `WorkspacesOn` count - the raise reads the plan,
    // so the rooms are the floor's open zones cut to the frames the view
    // draws, named "Work Floor {n}" counting the building's workspaces so
    // far, each of its zone's places over the desk area. The count below
    // reads the plan the raise reads.
    const std::uint32_t nightsLeft = site->daysLeft;
    made->RunFor(sim::kMinutesPerDay);
    building = BuildingWithId(made->State(), workplace);
    ASSERT_TRUE(building != nullptr);
    EXPECT_EQ(building->floors, 2U);
    sim::Building target = *building;
    target.floors = target.floors + nightsLeft;
    const mechapunk::LabInterior interior =
        mechapunk::PlanInterior(mechapunk::WorkplacePlanParams(target));
    std::uint32_t planned = 0;
    for (const mechapunk::LabFloorPlan& plan : interior.floors) {
        if (plan.floor != 1U) {
            continue;
        }
        for (const std::size_t zone : mechapunk::WorkspaceRoomsOfFloor(target, plan)) {
            ++planned;
        }
        break;
    }
    EXPECT_EQ(building->rooms.size(), planned + 1U)
        << "the office and the floor's plan zones";
    int workspaces = 0;
    for (const sim::Room& room : building->rooms) {
        EXPECT_EQ(room.owner, owner) << "the site's owner owns its rooms";
        if (room.kind == sim::RoomKind::SiteOffice) {
            EXPECT_EQ(room.floor, 0U) << "the office stays on the ground floor";
            continue;
        }
        EXPECT_EQ(room.kind, sim::RoomKind::Workspace);
        EXPECT_EQ(room.floor, 1U);
        EXPECT_EQ(room.name, std::format("Work Floor {}", workspaces + 1));
        // The zone's places over the desk area: the clamp's ends, 2 to 40.
        EXPECT_GE(room.capacity, 2U);
        EXPECT_LE(room.capacity, 40U);
        ++workspaces;
    }
    EXPECT_EQ(workspaces, planned) << "the floor above holds its plan's zones";
}

// A town with free beds that has stopped growing raises a workplace, though too
// few are out of work for jobs to read as short; one that grows does not, nor
// one whose beds are all taken.
// REQ-321
TEST(Construction, AStalledTownRaisesAWorkplace) {
    const auto workplaceSites = [](std::int64_t weekAgo, bool bedsFree) {
        sim::WorldState state =
            sim::World::Generate({.seed = 1, .robots = 30, .settings = sim::TownSettings()}).State();
        for (std::uint64_t day = 1; day <= 8; ++day) {
            sim::DailyStats stats;
            stats.day = day;
            stats.counted = sim::DayCounters{};
            stats.population = weekAgo;
            stats.residentsByClass.at(0) = 30;
            state.history.push_back(stats);
        }
        if (!bedsFree) {
            // Room for the robots there are and no more.
            for (sim::Building& building : state.city.buildings) {
                const auto lodgers = [&state](const sim::Room& room) {
                    return static_cast<std::uint32_t>(std::ranges::count(state.robots, room.id, &sim::Robot::apartment));
                };
                std::erase_if(building.rooms, [&](const sim::Room& room) {
                    return room.apartmentClass == sim::ApartmentClass::Dorm && lodgers(room) == 0;
                });
                for (sim::Room& room : building.rooms) {
                    if (room.apartmentClass == sim::ApartmentClass::Dorm) {
                        room.capacity = lodgers(room);
                    }
                }
            }
        }
        DropGoodsOfLostRooms(state);
        auto world = sim::World::FromState(std::move(state));
        EXPECT_TRUE(world.has_value()) << world.error();
        world->RunFor(sim::kMinutesPerDay);
        return std::ranges::count(world->State().projects, sim::ProjectReason::JobsShort, &sim::Project::reason);
    };
    EXPECT_EQ(workplaceSites(30, true), 1) << "stalled with free beds";
    EXPECT_EQ(workplaceSites(25, true), 0) << "still growing";
    EXPECT_EQ(workplaceSites(30, false), 0) << "no bed free";
}

// REQ-027
TEST(Construction, JobsNotShortLeavesNoWorkplace) {
    // A young city has work for nearly all its robots: at most 3 per cent are
    // out of work, under the 5 per cent the rule asks for, so over 30 nights
    // it raises no workplace - only homes, once its market fills up.
    sim::World world = sim::World::Generate({.seed = 5, .robots = 1000});
    const std::uint64_t highestAtStart = world.State().city.buildings.back().id.value;
    world.RunFor(30 * sim::kMinutesPerDay);
    const sim::WorldState& state = world.State();

    int raisedWorkplaces = 0;
    for (const sim::Building& building : state.city.buildings) {
        // A warehouse goes up for its trade, not for jobs (REQ-330).
        if (building.id.value > highestAtStart && building.kind == sim::BuildingKind::Workplace &&
            building.style != sim::BuildingStyle::Warehouse) {
            ++raisedWorkplaces;
        }
    }
    EXPECT_EQ(raisedWorkplaces, 0) << "the jobs rule bites only when jobs go";

    ASSERT_GE(state.history.size(), 7U);
    for (std::size_t day = state.history.size() - 7; day != state.history.size(); ++day) {
        EXPECT_LE(UnemploymentPercent(state.history[day]), kUnemploymentPercent - 1)
            << "day " << state.history[day].day;
    }
}
