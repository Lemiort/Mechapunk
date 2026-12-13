// The move-out tests of task S7b (redevelopment), split off
// `ConstructionTests.cpp` to make room: `World::ReviewDemolition`
// (sim/src/ConstructionDemolition.cpp) moves a Demolish project's building
// out before its floors come down - the venues close, the residents move the
// way an eviction moves them, a gang's turf goes, the notice counts down, and
// the floors come down once the notice has run and the building holds nobody.
// The raise, the demand and the empty-block demolition tests stay in
// `ConstructionTests.cpp`; the helpers this test needs - `Load`, `Remembers`,
// `SectorOrganization` and `BuildingWithId` - are restated here the way
// `ReadText` is in both fixture test files, so each file stands alone.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/Social.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << world.error();
    return std::move(*world);
}

bool Remembers(const sim::Robot& robot, sim::MemoryKind kind) {
    for (const sim::Memory& memory : robot.memories) {
        if (memory.kind == kind) {
            return true;
        }
    }
    return false;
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

// A venue kind whose shifts all end before midnight, so at the midnight
// review nobody stands in it and the demolition closes it for sure. The night
// kinds - bar, diner, charging bay, arcade, black market - have staff on shift
// inside at midnight, and the busy rule keeps them open until the next night.
bool DayOnlyVenue(sim::RoomKind kind) {
    return kind == sim::RoomKind::RepairShop || kind == sim::RoomKind::Shop ||
           kind == sim::RoomKind::Clinic;
}

}  // namespace

// A redevelopment demolition moves a home out before it comes down (task
// S7b): a generated city, one habitat's tenants marked with a Demolish
// project whose `noticeLeft` is the setting's default, and the notice's
// nights run. Afterwards no robot's apartment stands in the building, each
// tenant that moved carries the `Evicted` memory and walked there rather than
// jumped, a day-only venue's staff stand laid off and its unit empty, and
// the city stays valid and savable throughout.
TEST(Construction, ARedevelopmentMovesAHomeOutBeforeItComesDown) {
    // Task Z moved the town: seed 8 no longer has the tenants this needs;
    // seed 9 does (2026-12-13).
    sim::World start = sim::World::Generate({.seed = 9, .robots = 200});
    start.RunFor(sim::kMinutesPerDay + (23 * 60));  // Day 2, 23:00.
    sim::WorldState state = start.State();
    const sim::Tick startTick = start.CurrentTick();
    // The night-1 midnight the tenants move out at: the next whole day.
    const sim::Tick toMidnight =
        sim::kMinutesPerDay - (startTick % sim::kMinutesPerDay);
    const sim::Tick night1 = startTick + toMidnight;

    // Pick the habitat to mark: it has tenants, a day-only venue with staff at
    // 23:00, no project standing over it, and - the reading below is not to be
    // vacuous - nobody at 23:00 stands in or is on the way to any of its
    // day-only venue rooms, so the midnight review closes them for sure. A
    // day-only venue is never busy at midnight (its shifts end before then);
    // the night kinds keep their staff inside and the busy rule holds them
    // open, which is by design and not what this test reads.
    sim::EntityId target{};
    std::set<std::uint64_t> targetRooms;
    std::vector<sim::EntityId> tenants;  // robot ids with a home in the target
    // Each day-only venue room with staff, and the staff robot ids.
    std::vector<std::pair<sim::EntityId, std::vector<sim::EntityId>>> venues;

    for (const sim::Building& building : state.city.buildings) {
        if (building.kind != sim::BuildingKind::Habitat) {
            continue;
        }
        if (sim::IsUnderConstruction(state.projects, building.id)) {
            continue;  // a project already stands over it
        }
        std::set<std::uint64_t> rooms;
        for (const sim::Room& room : building.rooms) {
            rooms.insert(room.id.value);
        }
        std::vector<sim::EntityId> tenantsOf;
        for (const sim::Robot& robot : state.robots) {
            if (rooms.contains(robot.apartment.value)) {
                tenantsOf.push_back(robot.id);
            }
        }
        if (tenantsOf.empty()) {
            continue;
        }
        std::vector<std::pair<sim::EntityId, std::vector<sim::EntityId>>> venuesOf;
        for (const sim::Room& room : building.rooms) {
            if (!DayOnlyVenue(room.kind)) {
                continue;
            }
            std::vector<sim::EntityId> staff;
            for (const sim::Robot& robot : state.robots) {
                if (robot.workspace.IsValid() &&
                    robot.workspace.value == room.id.value) {
                    staff.push_back(robot.id);
                }
            }
            if (!staff.empty()) {
                venuesOf.push_back({room.id, std::move(staff)});
            }
        }
        if (venuesOf.empty()) {
            continue;
        }
        // Nobody stands in or heads for a day-only venue room of this block at
        // 23:00, so the midnight review finds them empty and closes them.
        std::set<std::uint64_t> venueRooms;
        for (const auto& [roomId, staff] : venuesOf) {
            venueRooms.insert(roomId.value);
        }
        bool standsInOne = false;
        for (const sim::Robot& robot : state.robots) {
            if (venueRooms.contains(robot.location.value) ||
                venueRooms.contains(robot.destination.value)) {
                standsInOne = true;
                break;
            }
        }
        if (standsInOne) {
            continue;
        }
        target = building.id;
        targetRooms = std::move(rooms);
        tenants = std::move(tenantsOf);
        venues = std::move(venuesOf);
        break;
    }
    ASSERT_TRUE(target.IsValid())
        << "the city has a habitat with tenants, a staffed day-only venue and "
           "nobody in it at 23:00";
    ASSERT_FALSE(tenants.empty());
    ASSERT_FALSE(venues.empty());

    // Keep the tenants off every other move-out path so the demolition's
    // move-out is the only one that fires. A debt eviction needs rent owed up
    // to `evictionNights` times the rent (CareersHomes.cpp); a move-up or a
    // shared flat needs savings to cover the new rent (the same file); and
    // `TradeProperty`'s buy-first-home needs a clean bill and a deposit
    // (Property.cpp). Zeroing each tenant's money and debt blocks all of them:
    // the credits go through `SetCredits`, the engine's own helper, which books
    // the removal as destroyed money so the city still adds up (rule 2) - the
    // money check counts a robot's credits but not its savings, and a debt is
    // not money, so savings and rent owed can be zeroed directly. A tenant
    // with no money cannot pay rent, so rent owed creeps back a night's rent at
    // a time - under the eviction threshold inside the notice's nights, and any
    // debt eviction that did fire would move the tenant to the cheapest free
    // place, which skips the building under demolition, never back into it.
    // Then set each tenant resting at home the night begins, so the review
    // moves it out and sets it walking the same night - the walk the test
    // reads below - and parks its next action at the midnight review, before
    // which it stays put.
    std::set<std::uint64_t> tenantIds;
    for (sim::EntityId tenant : tenants) {
        tenantIds.insert(tenant.value);
    }
    for (sim::Robot& robot : state.robots) {
        if (!tenantIds.contains(robot.id.value)) {
            continue;
        }
        sim::SetCredits(state, robot, 0);
        robot.savings = 0;
        robot.rentOwed = 0;
        robot.activity = sim::RobotActivity::Resting;
        robot.location = robot.apartment;
        robot.destination = {};
        robot.patrol = {};
        robot.route.clear();
        robot.nextActionAt = night1;
    }

    // The owner: the city's one Utilities organization (Founding.cpp). The
    // project's nights follow the S7a convention, ceil(floors / the rate), and
    // its notice is the setting's default. `noticeLeft` is declared last, so
    // it is listed last. The list stays sorted by building id as it is kept.
    const sim::Organization* utilities =
        SectorOrganization(state, sim::Sector::Utilities);
    ASSERT_TRUE(utilities != nullptr) << "the city has a power and water corporation";
    const sim::Building* targetBuilding = BuildingWithId(state, target);
    ASSERT_TRUE(targetBuilding != nullptr);
    const std::int64_t perNightFloors =
        state.settings.construction.demolishFloorsPerNight;
    const std::uint32_t nights =
        (targetBuilding->floors + static_cast<std::uint32_t>(perNightFloors) - 1) /
        static_cast<std::uint32_t>(perNightFloors);
    const std::uint32_t notice =
        static_cast<std::uint32_t>(state.settings.construction.noticeNights);
    ASSERT_GE(notice, 1U) << "the default notice gives the tenants nights to move";

    const sim::Project project{
        .building = target,
        .owner = utilities->id,
        .daysLeft = nights,
        .floorsDone = 0,
        .costSoFar = 0,
        .reason = sim::ProjectReason::Redevelopment,
        .kind = sim::ProjectKind::Demolish,
        .noticeLeft = notice,
    };
    const auto slot = std::ranges::lower_bound(
        state.projects, target, std::less{}, &sim::Project::building);
    state.projects.insert(slot, project);

    sim::World world = Load(std::move(state));

    // The first night: the review runs at the midnight the run lands on. The
    // tenants - all resting at home - move out and set off walking the same
    // night, the venues close, and the notice counts down but gates nothing
    // yet.
    world.RunFor(toMidnight);
    const sim::WorldState& afterNight1 = world.State();
    EXPECT_EQ(afterNight1.tick, night1);
    for (sim::EntityId tenant : tenants) {
        const sim::Robot* robot = world.FindRobot(tenant);
        ASSERT_TRUE(robot != nullptr);
        EXPECT_FALSE(targetRooms.contains(robot->apartment.value))
            << "tenant " << tenant.value << " still has a home in the building";
        EXPECT_TRUE(Remembers(*robot, sim::MemoryKind::Evicted))
            << "tenant " << tenant.value << " does not remember being evicted";
        // Walked, not jumped: a resting mover sets off the night it moves, so
        // it is walking on a planned route to its new home at the review.
        EXPECT_EQ(robot->activity, sim::RobotActivity::Walking)
            << "tenant " << tenant.value << " did not set off walking";
        EXPECT_FALSE(robot->route.empty())
            << "tenant " << tenant.value << " has no route to walk";
        EXPECT_EQ(robot->destination, robot->apartment)
            << "tenant " << tenant.value << " is not walking to its new home";
        EXPECT_EQ(robot->departedAt, night1)
            << "tenant " << tenant.value << " did not leave at the midnight";
    }
    // The day-only venues stand empty and their staff are laid off.
    for (const auto& [roomId, staff] : venues) {
        const auto room = world.Rooms().Find(roomId);
        ASSERT_TRUE(room.has_value()) << "venue room " << roomId.value << " is gone";
        EXPECT_EQ(room->room->kind, sim::RoomKind::VacantStore)
            << "venue room " << roomId.value << " did not close";
        for (sim::EntityId worker : staff) {
            const sim::Robot* laid = world.FindRobot(worker);
            ASSERT_TRUE(laid != nullptr);
            EXPECT_TRUE(Remembers(*laid, sim::MemoryKind::LostJob))
                << "venue staff " << worker.value << " was not laid off";
            EXPECT_FALSE(laid->workspace.IsValid())
                << "venue staff " << worker.value << " still has a workspace";
        }
    }
    EXPECT_TRUE(sim::ValidateWorldState(afterNight1).has_value())
        << sim::ValidateWorldState(afterNight1).error();

    // The rest of the notice's nights: the notice counts down to nothing and
    // the building's floors come down once it holds nobody.
    for (std::uint32_t night = 2; night <= notice; ++night) {
        world.RunFor(sim::kMinutesPerDay);
    }

    const sim::WorldState& after = world.State();
    // No robot's apartment stands in the building.
    for (const sim::Robot& robot : after.robots) {
        EXPECT_FALSE(targetRooms.contains(robot.apartment.value))
            << "robot " << robot.id.value << " still has a home in the building";
    }
    // Each tenant that moved still carries the `Evicted` memory and stands in
    // a home of its own outside the building.
    for (sim::EntityId tenant : tenants) {
        const sim::Robot* robot = world.FindRobot(tenant);
        ASSERT_TRUE(robot != nullptr);
        EXPECT_TRUE(Remembers(*robot, sim::MemoryKind::Evicted))
            << "tenant " << tenant.value << " does not remember being evicted";
        EXPECT_TRUE(robot->apartment.IsValid())
            << "tenant " << tenant.value << " has no home";
    }
    // The city stands valid, and saves and loads.
    EXPECT_TRUE(sim::ValidateWorldState(after).has_value())
        << sim::ValidateWorldState(after).error();
    auto json = sim::SerializeWorld(after);
    ASSERT_TRUE(json.has_value());
    auto loaded = sim::DeserializeWorld(*json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    auto resumed = sim::World::FromState(std::move(*loaded));
    ASSERT_TRUE(resumed.has_value()) << resumed.error();
    EXPECT_TRUE(sim::ValidateWorldState(resumed->State()).has_value());
}
