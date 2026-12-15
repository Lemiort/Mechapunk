// Venue firms (VenueFirms.cpp): robots found them for venues that open,
// a firm with no venue left is wound up, and a new city's venues are spread
// over many small firms.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <utility>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {
// A city of 400 a minute before its first midnight.
sim::WorldState BeforeMidnight() {
    sim::World start = sim::World::Generate({.seed = 6, .robots = 400});
    start.RunFor(sim::kMinutesPerDay - 1);
    return start.State();
}

std::set<std::uint64_t> BusyRooms(const sim::WorldState& state) {
    std::set<std::uint64_t> busy;
    for (const sim::Robot& robot : state.robots) {
        busy.insert(robot.location.value);
        busy.insert(robot.destination.value);
    }
    return busy;
}

// Empties a venue as a closing does: its staff laid off, the unit vacant.
void Vacate(sim::WorldState& state, sim::Room& room) {
    for (sim::Robot& robot : state.robots) {
        if (robot.workspace == room.id) {
            robot.workspace = {};
            robot.jobLevel = 0;
        }
    }
    room.kind = sim::RoomKind::VacantStore;
    room.name = "Empty Unit";
}

void ExpectValid(const sim::WorldState& state) {
    const auto valid = sim::ValidateWorldState(state);
    EXPECT_TRUE(valid.has_value()) << valid.error();
}
}  // namespace

TEST(VenueFirms, ARobotWithSavingsFoundsAFirmAndRunsTheVenue) {
    sim::WorldState state = BeforeMidnight();
    state.settings.venues.openUnitPercent = 100;
    // Every robot has savings enough; the bank lends what it lacks.
    for (sim::Robot& robot : state.robots) {
        robot.savings += 5000;
    }
    // Bars are in demand: the midnight review reopens an empty floor-0 unit
    // as the kind most wanted, and bars priced up are wanted.
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Bar) {
                room.pricePercent = 150;
            }
        }
    }
    // A floor-0 room no one is in stands empty for the midnight review. A bar
    // is the preferred target; when the day's last minute has someone in every
    // bar, any floor-0 room that is not a home, a station or a crew room will
    // do — the unit reopens as the wanted kind, not as the kind it was.
    const std::set<std::uint64_t> busy = BusyRooms(state);
    const auto freeFloor0 = [&](const sim::Room& room) {
        return room.floor == 0 && !busy.contains(room.id.value) &&
               room.kind != sim::RoomKind::Apartment && room.kind != sim::RoomKind::PoliceStation &&
               room.kind != sim::RoomKind::CrewRoom;
    };
    bool vacated = false;
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (!vacated && room.kind == sim::RoomKind::Bar && freeFloor0(room)) {
                Vacate(state, room);
                vacated = true;
            }
        }
    }
    if (!vacated) {
        for (sim::Building& building : state.city.buildings) {
            for (sim::Room& room : building.rooms) {
                if (freeFloor0(room)) {
                    Vacate(state, room);
                    vacated = true;
                    break;
                }
            }
            if (vacated) {
                break;
            }
        }
    }
    ASSERT_TRUE(vacated);
    std::set<std::uint64_t> before;
    for (const sim::Organization& organization : state.economy.organizations) {
        before.insert(organization.id.value);
    }
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    world->RunFor(1);

    const sim::WorldState& after = world->State();
    std::size_t founded = 0;
    for (const sim::Organization& firm : after.economy.organizations) {
        if (before.contains(firm.id.value)) {
            continue;
        }
        ASSERT_EQ(firm.sector, sim::Sector::Venues);
        ASSERT_EQ(firm.owners.size(), 1U) << firm.name;
        EXPECT_GT(firm.credits, 0) << "the founder put its capital in";
        // The founder works in the venue its firm runs.
        const auto founder = std::ranges::find(after.robots, firm.owners.front().owner, &sim::Robot::id);
        ASSERT_NE(founder, after.robots.end());
        const auto job = world->Rooms().Find(founder->workspace);
        ASSERT_TRUE(job.has_value()) << firm.name << ": the founder has no job";
        EXPECT_EQ(job->room->owner, firm.id);
        EXPECT_TRUE(sim::IsVenue(job->room->kind));
        ++founded;
    }
    EXPECT_GE(founded, 1U);
    ExpectValid(after);
}

TEST(VenueFirms, AFirmWithNoVenueLeftIsWoundUp) {
    sim::WorldState state = BeforeMidnight();
    state.settings.venues.openUnitPercent = 0;  // Nobody reopens the units tonight.
    const std::set<std::uint64_t> busy = BusyRooms(state);
    // A firm whose venues nobody is in.
    std::map<std::uint64_t, bool> free;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (sim::IsVenue(room.kind)) {
                const auto [at, added] = free.try_emplace(room.owner.value, true);
                at->second = at->second && !busy.contains(room.id.value);
            }
        }
    }
    const auto pick = std::ranges::find_if(free, [](const auto& entry) { return entry.second; });
    ASSERT_NE(pick, free.end());
    const sim::EntityId firm{pick->first};
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (sim::IsVenue(room.kind) && room.owner == firm) {
                Vacate(state, room);
            }
        }
    }
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    world->RunFor(1);
    const sim::WorldState& after = world->State();
    // The wound-up firm stays in the economy as a husk (task Y): closed, its
    // owners cleared, never erased.
    const auto husk = std::ranges::find(after.economy.organizations, firm, &sim::Organization::id);
    ASSERT_NE(husk, after.economy.organizations.end()) << "the firm is not erased";
    EXPECT_FALSE(sim::IsOpen(*husk)) << "the husk is closed";
    EXPECT_NE(husk->closedAt, 0) << "closedAt names the night it was wound up";
    EXPECT_TRUE(husk->owners.empty()) << "its owners are cleared";
    // Its former venues stand empty and keep the husk as owner until they
    // reopen.
    for (const sim::Building& building : after.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (room.owner == firm) {
                EXPECT_EQ(room.kind, sim::RoomKind::VacantStore) << room.name;
            }
        }
    }
    ExpectValid(after);
}

TEST(VenueFirms, ANewCitySpreadsItsVenuesOverManyFirms) {
    const sim::World world = sim::World::Generate({.seed = 6, .robots = 2000});
    const sim::WorldState& state = world.State();
    std::map<std::uint64_t, std::size_t> held;
    std::size_t venues = 0;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (sim::IsVenue(room.kind)) {
                ++held[room.owner.value];
                ++venues;
            }
        }
    }
    ASSERT_GT(venues, 10U);
    // Every venue belongs to a firm a robot founded: the firm is open, in the
    // venues sector, and names its founder (task Y).
    for (const auto& [owner, count] : held) {
        const auto firm = std::ranges::find(state.economy.organizations, sim::EntityId{owner},
                                            &sim::Organization::id);
        ASSERT_NE(firm, state.economy.organizations.end()) << "firm " << owner;
        EXPECT_EQ(firm->sector, sim::Sector::Venues) << firm->name;
        EXPECT_TRUE(sim::IsOpen(*firm)) << firm->name;
        EXPECT_TRUE(firm->founder.IsValid()) << firm->name;
    }
    // The venues sit with many small firms: at most one firm is a chain — the
    // debt-free firm with the most spare credits that took the rooms no
    // founder could afford — and every other firm runs what it founded.
    std::size_t chains = 0;
    for (const auto& [owner, count] : held) {
        chains += count > 2 ? 1 : 0;
    }
    EXPECT_LE(chains, 1U);
}
