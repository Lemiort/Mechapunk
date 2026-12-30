// Venue firms (VenueFirms.cpp): robots found them for venues that open, a
// founder that already owns one adds a new venue to it, a firm with no venue
// left is wound up, and a new city's venues are spread over many small firms.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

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

// REQ-185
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
               room.kind != sim::RoomKind::CrewRoom && !sim::IsClerksRoom(room.kind) &&
               room.kind != sim::RoomKind::StationHall && room.kind != sim::RoomKind::Square;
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

// A founder that already owns an open venue firm adds a venue the midnight
// review reopens to that firm instead of founding another (task Y): it puts
// the capital in and takes shares for it, and no new firm appears. Every
// venue firm's founder is debt-free and funded for the night and no other
// robot can afford a venue, so whichever founder the review picks, it adds
// to a firm it already owns. (A founder keeps the job it has — the adding
// path never moves it — but the night's own firings and closings move other
// robots' work, so the test reads the firms and shares, not the jobs.)
// REQ-186
TEST(VenueFirms, AFounderAddsANewVenueToItsFirm) {
    sim::WorldState state = BeforeMidnight();
    state.settings.venues.openUnitPercent = 100;
    // No dividend can put credits into a robot that founded no firm before
    // the midnight review picks its founder.
    state.settings.economy.dividendPercent = 0;
    // Bars are in demand: the midnight review reopens an empty floor-0 unit
    // as the kind most wanted, and bars priced up are wanted.
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Bar) {
                room.pricePercent = 150;
            }
        }
    }
    // The founders: the robots every open venue firm names. Each of them owns
    // a firm it founded, so a founder the review picks always adds to one.
    std::set<std::uint64_t> founders;
    for (const sim::Organization& firm : state.economy.organizations) {
        if (firm.kind != sim::OrganizationKind::Corporation ||
            firm.sector != sim::Sector::Venues || !sim::IsOpen(firm) ||
            !firm.founder.IsValid()) {
            continue;
        }
        if (std::ranges::find(state.robots, firm.founder, &sim::Robot::id) !=
            state.robots.end()) {
            founders.insert(firm.founder.value);
        }
    }
    ASSERT_FALSE(founders.empty());
    // The firm's founder holds so many shares of it before the night.
    std::map<std::pair<std::uint64_t, std::uint64_t>, std::uint32_t> sharesBefore;
    for (const sim::Organization& firm : state.economy.organizations) {
        if (firm.kind != sim::OrganizationKind::Corporation ||
            firm.sector != sim::Sector::Venues || !sim::IsOpen(firm)) {
            continue;
        }
        for (const sim::Share& share : firm.owners) {
            sharesBefore[{firm.id.value, share.owner.value}] += share.shares;
        }
    }
    // The founders are debt-free with the capital beyond their pocket money;
    // every other robot has nothing, so the review can pick a founder only.
    std::int64_t taken = 0;
    for (sim::Robot& robot : state.robots) {
        if (founders.contains(robot.id.value)) {
            std::erase_if(state.economy.loans,
                          [robot](const sim::Loan& loan) { return loan.borrower == robot.id; });
            robot.savings = 10000;
        } else {
            taken += robot.credits;
            robot.credits = 0;
            robot.savings = 0;
        }
    }
    // The money the city no longer holds stays accounted for as destroyed,
    // so the economy still adds up.
    state.economy.destroyed += taken;
    // A floor-0 room no one is in stands empty for the midnight review. Its
    // firm keeps other venues, so no firm is wound up the night a venue
    // reopens.
    std::map<std::uint64_t, std::size_t> held;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (sim::IsVenue(room.kind)) {
                ++held[room.owner.value];
            }
        }
    }
    const std::set<std::uint64_t> busy = BusyRooms(state);
    const auto freeFloor0 = [&](const sim::Room& room) {
        return room.floor == 0 && !busy.contains(room.id.value) &&
               room.kind != sim::RoomKind::Apartment &&
               room.kind != sim::RoomKind::PoliceStation &&
               room.kind != sim::RoomKind::CrewRoom &&
               room.kind != sim::RoomKind::VacantStore &&
               held[room.owner.value] >= 2;
    };
    bool vacated = false;
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (!vacated && freeFloor0(room)) {
                Vacate(state, room);
                vacated = true;
                break;
            }
        }
    }
    ASSERT_TRUE(vacated);
    std::set<std::uint64_t> vacantBefore;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::VacantStore) {
                vacantBefore.insert(room.id.value);
            }
        }
    }
    std::set<std::uint64_t> firmsBefore;
    for (const sim::Organization& firm : state.economy.organizations) {
        firmsBefore.insert(firm.id.value);
    }
    // The night review sends a dorm-dweller out looking for a flat of its own
    // every night, however little it has saved (CareersHomes.cpp), and the
    // review picks a founder that is home when it picks: every robot resting
    // in this city sleeps in a dorm bed, so a resting founder moves - before
    // the night - into a flat that already has flatmates and a bed free, where
    // the night's own reviews leave a robot alone.
    std::map<std::uint64_t, const sim::Building*> buildingOf;
    std::map<std::uint64_t, const sim::Room*> roomOf;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            buildingOf[room.id.value] = &building;
            roomOf[room.id.value] = &room;
        }
    }
    const auto isDorm = [&](const sim::Building& building, const sim::Room& room) {
        return room.apartmentClass == sim::ApartmentClass::Dorm ||
               building.style == sim::BuildingStyle::Dorm ||
               (building.kind == sim::BuildingKind::Habitat &&
                building.name.starts_with("Dormitory"));
    };
    std::map<std::uint64_t, std::uint32_t> occupants;
    for (const sim::Robot& robot : state.robots) {
        ++occupants[robot.apartment.value];
    }
    std::vector<std::pair<std::uint64_t, std::size_t>> shared, spare;
    for (const auto& [id, room] : roomOf) {
        if (room->kind != sim::RoomKind::Apartment ||
            isDorm(*buildingOf[id], *room)) {
            continue;
        }
        const std::uint32_t living = occupants[id];
        if (living >= room->capacity) {
            continue;
        }
        (living > 0 ? shared : spare).push_back({id, room->capacity - living});
    }
    std::size_t sharedAt = 0, spareAt = 0;
    for (sim::Robot& robot : state.robots) {
        if (!founders.contains(robot.id.value) ||
            robot.activity != sim::RobotActivity::Resting) {
            continue;
        }
        const auto home = roomOf.find(robot.apartment.value);
        if (home == roomOf.end() ||
            !isDorm(*buildingOf[robot.apartment.value], *home->second)) {
            continue;
        }
        std::pair<std::uint64_t, std::size_t>* flat = nullptr;
        while (sharedAt < shared.size() && shared[sharedAt].second == 0) {
            ++sharedAt;
        }
        if (sharedAt < shared.size()) {
            flat = &shared[sharedAt];
        } else {
            while (spareAt < spare.size() && spare[spareAt].second == 0) {
                ++spareAt;
            }
            if (spareAt < spare.size()) {
                flat = &spare[spareAt];
            }
        }
        ASSERT_NE(flat, nullptr) << "no flat free for the resting founders";
        robot.apartment = sim::EntityId{flat->first};
        robot.location = robot.apartment;
        --flat->second;
    }
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    world->RunFor(1);

    const sim::WorldState& after = world->State();
    // No new firm: every unit that reopens as a venue joins a firm that was
    // already open, however many reopen.
    EXPECT_EQ(after.economy.organizations.size(), firmsBefore.size());
    std::size_t reopened = 0;
    for (const sim::Building& building : after.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (!vacantBefore.contains(room.id.value) || !sim::IsVenue(room.kind)) {
                continue;  // the unit stayed empty, or City Hall took it as a station
            }
            ++reopened;
            const auto firm = std::ranges::find(after.economy.organizations, room.owner,
                                                &sim::Organization::id);
            ASSERT_NE(firm, after.economy.organizations.end())
                << room.name << " joined no firm";
            ASSERT_TRUE(firmsBefore.contains(firm->id.value))
                << room.name << " joined a firm that is new";
            EXPECT_TRUE(sim::IsOpen(*firm)) << room.name << " joined a closed firm";
            // The firm names a funded founder as its owner, and that
            // founder's stake grew with the capital it put in.
            const auto share = std::ranges::find(firm->owners, firm->founder,
                                                 &sim::Share::owner);
            ASSERT_NE(share, firm->owners.end())
                << room.name << ": the firm's founder holds no share";
            EXPECT_TRUE(founders.contains(firm->founder.value))
                << room.name << " joined a firm no funded founder owns";
            const std::uint32_t stakeBefore = sharesBefore[{firm->id.value, firm->founder.value}];
            EXPECT_GT(share->shares, stakeBefore)
                << room.name << ": the founder's stake did not grow";
        }
    }
    ASSERT_GE(reopened, 1U);
    ExpectValid(after);
}

// REQ-188 REQ-189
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

// REQ-187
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
