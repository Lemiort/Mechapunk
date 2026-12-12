// Tests for steps D2b and D2b2 of task D (construction): `World::ReviewConstruction`
// (sim/src/Construction.cpp) pays a site its supplies, raises one floor a night,
// ends the project when its nights are up, and starts a habitat when the
// market's homes have stood under a quarter empty for seven nights, or a
// workplace when over 5 per cent of the robots have been out of work for
// seven nights. A site started this way has its site office on the ground
// floor, owned by the project's owner - the tests that read the office itself
// live in `tests/SiteOfficeTests.cpp`, and the tests of what a site pays and
// records - its supplies, its cost so far, its reason - in
// `tests/SiteSuppliesTests.cpp`, both split by topic as D2c3 split the venue
// tests from the housing ones. To make room (task S7a, step S7a) the plot a
// site takes - the free corner nearest the middle of the grid - moved to
// `tests/ConstructionPlotsTests.cpp` and the demands a raise records to
// `tests/ConstructionDemandTests.cpp`; here stands the test of the other kind
// of project: a Demolish project taking an empty building down floor by floor.

#include <gtest/gtest.h>

#include <cstdlib>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include "mechapunk/sim/Careers.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace sim = mechapunk::sim;

namespace {

// The homes the architect's plan gives floor `floor` of `building` read at
// the height it will reach, `targetFloors` (task S5b): a construction raise
// reads the plan at its target height with the demand `World::HomeDemand()`
// asks, which is private - so the demand is restated here the way it counts:
// the market's homes in the city (`ApartmentClass::Studio` up) and the
// robots in them, `CountResidents`' way. No robot moves home between the
// midnight the review raises and the end of the day the test reads.
[[nodiscard]] std::size_t PlanHomesOn(const sim::World& world,
                                      const sim::Building& building,
                                      std::uint32_t targetFloors, std::uint32_t floor) {
    std::map<sim::EntityId, std::int64_t> residents;
    for (const sim::Robot& robot : world.State().robots) {
        ++residents[robot.apartment];
    }
    std::array<std::int64_t, 4> homes{};
    std::array<std::int64_t, 4> empty{};
    for (const sim::Building& each : world.State().city.buildings) {
        for (const sim::Room& room : each.rooms) {
            if (room.kind != sim::RoomKind::Apartment) {
                continue;
            }
            const std::size_t kind = static_cast<std::size_t>(room.apartmentClass);
            if (kind < 2) {
                continue;
            }
            ++homes.at(kind - 2);
            empty.at(kind - 2) += residents.count(room.id) == 0 ? 1 : 0;
        }
    }
    std::array<std::uint16_t, 4> demand{};
    for (std::size_t kind = 0; kind != demand.size(); ++kind) {
        demand[kind] = homes[kind] == 0
                           ? 10
                           : static_cast<std::uint16_t>(
                                 std::lround(10.0 +
                                             90.0 * static_cast<double>(homes[kind] - empty[kind]) /
                                                 static_cast<double>(homes[kind])));
    }
    sim::Building target = building;
    target.floors = targetFloors;
    const mechapunk::LabInterior interior =
        mechapunk::PlanInterior(mechapunk::HabitatPlanParams(target, demand));
    std::size_t held = 0;
    for (const mechapunk::LabFloorPlan& plan : interior.floors) {
        if (plan.floor != floor) {
            continue;
        }
        for (const mechapunk::LabUnit& unit : plan.units) {
            const sim::ApartmentClass kind = mechapunk::ClassOf(unit.kind);
            if (kind != sim::ApartmentClass::None &&
                (kind == sim::ApartmentClass::Dorm || floor != 0)) {
                ++held;
            }
        }
    }
    return held;
}

// The economy's organization of a sector, in the order `Economy` keeps them;
// the city has one Utilities organization, the power and water corporation
// (Founding.cpp), which a demolition's owner is.
[[nodiscard]] const sim::Organization* SectorOrganization(
    const sim::WorldState& state, sim::Sector sector) {
    for (const sim::Organization& organization : state.economy.organizations) {
        if (organization.sector == sector) {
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

TEST(Construction, GrowsOneFloorPerNightAndEndsWhenDone) {
    sim::World world = sim::World::Generate({.seed = 5, .robots = 1000});
    const sim::Project* site = RunUntilSiteOf(world, 40, sim::BuildingKind::Habitat);
    ASSERT_TRUE(site != nullptr) << "no habitat site in 40 days";
    const sim::EntityId home = site->building;

    // One night: a floor more, one night less, and the homes of that floor.
    world.RunFor(sim::kMinutesPerDay);
    const sim::Building* building = BuildingWithId(world.State(), home);
    ASSERT_TRUE(building != nullptr);
    EXPECT_EQ(building->floors, 2U);
    const auto going = std::ranges::find_if(
        world.State().projects, [home](const sim::Project& each) {
            return each.building == home;
        });
    ASSERT_TRUE(going != world.State().projects.end());
    EXPECT_EQ(going->daysLeft, 5U);
    EXPECT_EQ(going->floorsDone, 2U);
    // As many homes as the floor's plan holds (task S5b): the floor is read
    // off the architect's plan at the height the site will reach - the floors
    // standing plus the nights it has left - so the count is asked of the
    // plan the raise read rather than written down.
    ASSERT_FALSE(building->rooms.empty());
    const auto held = static_cast<int>(PlanHomesOn(
        world, *building, building->floors + going->daysLeft, 1));
    // Kept non-vacuous, not tied to a count: once the workspaces came from
    // the plan (S5c) seed 5's first habitat site grew a deck-access megablock
    // whose new floor holds two homes, where the old floor of three assumed a
    // taller site (2026-12-09); the equalities below ask the plan the count.
    EXPECT_GE(held, 1) << sim::StyleName(building->style);
    EXPECT_EQ(building->rooms.size(), static_cast<std::size_t>(held) + 1)
        << "the office and the homes of the floor";
    int homes = 0;
    for (const sim::Room& room : building->rooms) {
        if (room.kind == sim::RoomKind::SiteOffice) {
            EXPECT_EQ(room.floor, 0U) << "the office is on the ground floor";
            continue;
        }
        EXPECT_EQ(room.floor, 1U) << "the new floor";
        EXPECT_TRUE(room.owner.IsValid());
        EXPECT_NE(room.apartmentClass, sim::ApartmentClass::None);
        EXPECT_GT(room.rent, 0U);
        ++homes;
    }
    EXPECT_EQ(homes, held) << "the homes the low floor holds";

    // The rest of its nights: the site's Build project ends and the building
    // is ordinary. A redevelopment's demolition (S7c) may stand on the
    // finished block that night, but its notice and floors come down in
    // later passes - no concern of this test.
    const auto stillUp = [home](const sim::WorldState& state) {
        return std::ranges::find_if(state.projects, [home](const sim::Project& each) {
                   return each.building == home &&
                          each.kind == sim::ProjectKind::Build;
               }) != state.projects.end();
    };
    for (int guard = 0; guard != 10; ++guard) {
        world.RunFor(sim::kMinutesPerDay);
        if (!stillUp(world.State())) {
            break;
        }
    }
    EXPECT_FALSE(stillUp(world.State()));
    building = BuildingWithId(world.State(), home);
    ASSERT_TRUE(building != nullptr);
    EXPECT_EQ(building->floors, 7U) << "the ground floor and six of homes";
    std::vector<std::uint32_t> homesPerFloor(building->floors, 0);
    for (const sim::Room& room : building->rooms) {
        ASSERT_LT(room.floor, building->floors);
        if (room.kind == sim::RoomKind::Apartment) {
            ++homesPerFloor[room.floor];
        }
    }
    EXPECT_EQ(homesPerFloor[0], 0U) << "the ground floor holds the office, not homes";
    for (std::size_t floor = 1; floor != homesPerFloor.size(); ++floor) {
        EXPECT_GT(homesPerFloor[floor], 0U) << "floor " << floor;
    }
}

TEST(Construction, ADemolitionTakesAnEmptyBuildingDownFloorByFloor) {
    // The other kind of project (task S7a): a hand-made empty block on free
    // land, and a Demolish project of the nights a 12-floor building takes at
    // the default rate - three. The power and water corporation pays
    // `demolitionCostNight` a night, the top floors go first, and the last
    // night leaves the land free again - no plot is inserted (task X, step
    // X7c1) and the frontage is the block's own (task X, step X7c2). The
    // block holds nobody: tenants and a gang's turf are S7b-S7c's concern.
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 1000}).State();

    // The owner: the city's one Utilities organization (Founding.cpp).
    const sim::Organization* utilities =
        SectorOrganization(state, sim::Sector::Utilities);
    ASSERT_TRUE(utilities != nullptr) << "the city has a power and water corporation";
    const sim::EntityId owner = utilities->id;
    const std::int64_t creditsAtStart = utilities->credits;

    // The whole night's ask moves at a 100 per cent supply share, so the
    // demolition's cost is exactly `demolitionCostNight` (PaySupplies,
    // Money.cpp); at the default 95 per cent it would be 190.
    state.settings.economy.utilitySupplyPercent = 100;
    const std::int64_t perNight = state.settings.construction.demolitionCostNight;
    const std::uint32_t perNightFloors = state.settings.construction.demolishFloorsPerNight;
    const std::uint32_t nights = (12 + perNightFloors - 1) / perNightFloors;
    ASSERT_EQ(nights, 3U) << "the default rate takes a 12-floor building down in three nights";

    // The hand-made block stands on the free land near the grid's first node
    // (task X, step X7c2): `FindFrontage` finds a frontage the building's
    // default lot fits on the land no building has taken, and the block stands
    // where `EntranceOf` puts it - the edge end nearer the lot. The allocator's
    // id is the highest there is, so the block stands at the end of
    // `city.buildings`, still sorted by id.
    const sim::LandMap land = sim::LandOf(state.city);
    const sim::Building defaults{};
    const std::optional<sim::Frontage> frontage = sim::FindFrontage(
        state.city, land, sim::NodeId{0}, defaults.lotWidth, defaults.lotDepth, 2);
    ASSERT_TRUE(frontage.has_value()) << "the land near the first node holds a lot";
    const sim::NodeId handmadeNode =
        sim::EntranceOf(state.city, *frontage, defaults.lotWidth);
    const sim::EntityId block = state.ids.Allocate();
    sim::Building handmade{
        .id = block,
        .name = "Demolition Block",
        .kind = sim::BuildingKind::Habitat,
        .entrance = handmadeNode,
        .floors = 12,
        .frontage = *frontage,
    };
    const sim::LandRect blockLot = sim::LotRect(state.city, *frontage,
                                                defaults.lotWidth, defaults.lotDepth);
    state.city.buildings.push_back(std::move(handmade));

    // The project's start sets its nights: ceil(floors / the rate), the way
    // S7c's owner rule will set them too. The reason is no shortage's: a
    // Redevelopment demolition must be followed by the Build site of the new
    // floors on the node it stood on (S7c), and this test asks the plain
    // demolition's business - the floors down, the node left to the land -
    // leaving the redevelopment's follow-up to
    // `tests/ConstructionRedevelopmentTests.cpp`.
    state.projects.push_back(sim::Project{
        .building = block,
        .owner = owner,
        .daysLeft = nights,
        .floorsDone = 0,
        .costSoFar = 0,
        .reason = sim::ProjectReason::Unknown,
        .kind = sim::ProjectKind::Demolish,
    });

    auto made = sim::World::FromState(std::move(state));
    ASSERT_TRUE(made.has_value()) << made.error();

    // Night by night: the owner's credits down by the night's price and the
    // project's cost so far up by it, the top floors gone, and - the midnight
    // rollover having cleared the books before the review ran - the
    // demolition the only thing in the corporation's supplies book. No other
    // path pays the corporation between the readings: the rent and upkeep it
    // receives at midnight go straight back into the supply market at the 100
    // per cent share, and no robot owns an apartment for the property market
    // to trade.
    for (std::uint32_t night = 1; night != nights + 1; ++night) {
        made->RunFor(sim::kMinutesPerDay);
        const sim::WorldState& after = made->State();
        const sim::Organization* corporation =
            SectorOrganization(after, sim::Sector::Utilities);
        ASSERT_TRUE(corporation != nullptr);
        EXPECT_EQ(corporation->credits,
                  creditsAtStart - static_cast<std::int64_t>(night) * perNight)
            << "night " << night;
        EXPECT_EQ(corporation->today.supplies, perNight) << "night " << night;
        const sim::Building* standing = BuildingWithId(after, block);
        if (night != nights) {
            ASSERT_TRUE(standing != nullptr) << "night " << night;
            EXPECT_EQ(standing->floors, 12U - perNightFloors * night)
                << "night " << night;
            const auto going = std::ranges::find_if(
                after.projects, [block](const sim::Project& each) {
                    return each.building == block;
                });
            ASSERT_TRUE(going != after.projects.end()) << "night " << night;
            EXPECT_EQ(going->costSoFar, static_cast<std::int64_t>(night) * perNight)
                << "night " << night;
            EXPECT_EQ(going->daysLeft, nights - night) << "night " << night;
        } else {
            EXPECT_TRUE(standing == nullptr) << "the last floor is down";
        }
    }

    // The land is left free again: the block's own lot - its frontage's lot -
    // fits the land of the city without it, and - task X, step X7c1 - the
    // demolition inserts no plot, so the saved list holds none for the node
    // the block stood on.
    const sim::WorldState& after = made->State();
    EXPECT_TRUE(sim::LandOf(after.city).Fits(blockLot))
        << "the demolition leaves the block's lot free on the land";
    for (const sim::CityLot& lot : after.city.lots) {
        EXPECT_NE(lot.node, handmadeNode)
            << "the demolition inserts no plot (task X, step X7c1)";
    }

    // The city stands valid without the block, and the world saves and loads
    // with no project standing and the land still free.
    EXPECT_TRUE(sim::ValidateWorldState(after).has_value())
        << sim::ValidateWorldState(after).error();
    auto json = sim::SerializeWorld(after);
    ASSERT_TRUE(json.has_value());
    auto loaded = sim::DeserializeWorld(*json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    auto resumed = sim::World::FromState(std::move(*loaded));
    ASSERT_TRUE(resumed.has_value()) << resumed.error();
    EXPECT_TRUE(BuildingWithId(resumed->State(), block) == nullptr);
    EXPECT_TRUE(sim::LandOf(resumed->State().city).Fits(blockLot))
        << "the save keeps the land free the demolition left";
    EXPECT_TRUE(resumed->State().projects.empty()) << "the city started no site of its own";
}

TEST(Construction, KeepsTheCityValidAndSavable) {
    // A city with sites going up: every project names a building of the city,
    // owns its rooms and has no finished floor the building does not have.
    auto made = sim::World::FromState(JobsTakenState(5, 1000));
    ASSERT_TRUE(made.has_value()) << made.error();
    made->RunFor(12 * sim::kMinutesPerDay);
    const sim::WorldState& state = made->State();
    EXPECT_FALSE(state.projects.empty()) << "the sites are going up";

    for (const sim::Project& project : state.projects) {
        const sim::Building* building = ProjectBuilding(state, project);
        ASSERT_TRUE(building != nullptr) << project.building.value;
        EXPECT_GE(building->floors, project.floorsDone);
        EXPECT_GT(project.daysLeft, 0U) << "a finished site is dropped";
        int offices = 0;
        for (const sim::Room& room : building->rooms) {
            EXPECT_EQ(room.owner, project.owner) << "the site's owner owns its rooms";
            if (room.kind == sim::RoomKind::SiteOffice) {
                EXPECT_EQ(room.floor, 0U) << "the office is on the ground floor";
                ++offices;
                continue;
            }
            EXPECT_GT(room.floor, 0U) << "homes and workspaces are above it";
        }
        EXPECT_EQ(offices, 1) << "every site going up has its office";
    }
    EXPECT_TRUE(sim::ValidateWorldState(state).has_value())
        << sim::ValidateWorldState(state).error();
    EXPECT_TRUE(sim::ValidateEconomy(state).has_value())
        << sim::ValidateEconomy(state).error();

    // The new buildings and rooms survive a save.
    auto json = sim::SerializeWorld(state);
    ASSERT_TRUE(json.has_value());
    auto loaded = sim::DeserializeWorld(*json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    auto resumed = sim::World::FromState(std::move(*loaded));
    ASSERT_TRUE(resumed.has_value()) << resumed.error();
    EXPECT_EQ(resumed->State().projects.size(), state.projects.size());
    EXPECT_EQ(resumed->State().city.buildings.size(), state.city.buildings.size());
}

TEST(Construction, RunsTheSameWayTwice) {
    // Construction takes no random number and walks saved lists in order,
    // so the same city raises the same buildings on every run (rule 1).
    auto run = [](std::uint64_t seed) {
        auto made = sim::World::FromState(JobsTakenState(seed, 1000));
        EXPECT_TRUE(made.has_value());
        made->RunFor(12 * sim::kMinutesPerDay);
        auto json = sim::SerializeWorld(made->State());
        EXPECT_TRUE(json.has_value());
        return *json;
    };
    const std::string first = run(5);
    const std::string second = run(5);
    EXPECT_EQ(first, second);
    EXPECT_NE(first, run(6)) << "a different seed still gives a different city";
}

