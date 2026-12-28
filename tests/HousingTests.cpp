#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <utility>
#include <set>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace sim = mechapunk::sim;

// Friends who rent move in together, into a flat with a bedroom each,
// remember doing so, and split its rent.
TEST(Housing, FriendsShareFlats) {
    sim::World world = sim::World::Generate({.seed = 4, .robots = 1000});
    std::map<std::uint64_t, std::int64_t> rentPaid;
    std::map<std::uint64_t, sim::EntityId> paidFor;
    world.RunFor(20 * sim::kMinutesPerDay);
    // Those behind with the rent pay what they owe on top of tonight's.
    std::set<std::uint64_t> behind;
    for (const sim::Robot& robot : world.State().robots) {
        if (robot.rentOwed > 0) {
            behind.insert(robot.id.value);
        }
    }
    world.SetEventSink([&](const sim::SimEvent& event) {
        if (event.kind == sim::EventKind::RentPaid) {
            rentPaid[event.robot.value] = event.credits;
            paidFor[event.robot.value] = event.room;
        }
    });
    world.RunFor(sim::kMinutesPerDay);
    std::int64_t movedIn = 0;
    for (const sim::DailyStats& day : world.State().history) {
        movedIn += day.counted.movedInTogether;
    }
    EXPECT_GT(movedIn, 0);
    std::map<std::uint64_t, std::vector<const sim::Robot*>> homes;
    for (const sim::Robot& robot : world.State().robots) {
        homes[robot.apartment.value].push_back(&robot);
    }
    std::size_t shared = 0;
    for (const auto& [apartment, residents] : homes) {
        if (residents.size() < 2) {
            continue;
        }
        ++shared;
        const sim::Room& flat = *world.Rooms().Find(sim::EntityId{apartment})->room;
        EXPECT_GE(sim::Sleeps(flat.apartmentClass), residents.size()) << flat.name;
        for (const sim::Robot* robot : residents) {
            if (behind.contains(robot->id.value) || flat.owner == robot->id || rentPaid[robot->id.value] == 0 || robot->rentOwed > 0 ||
                paidFor[robot->id.value] != robot->apartment) {
                // Owners pay upkeep; those short tonight paid less; and one
                // who moved in after the rent paid it for its old home.
                continue;
            }
            // Its share of tonight's market rent.
            const auto kind = static_cast<std::size_t>(flat.apartmentClass);
            const std::int64_t rent =
                static_cast<std::int64_t>(flat.rent) * world.State().economy.rentPercent.at(kind - 2) / 100;
            const auto sharers = static_cast<std::int64_t>(residents.size());
            // The market rent moved a point after the rent was paid.
            EXPECT_NEAR(static_cast<double>(rentPaid[robot->id.value]),
                        static_cast<double>((rent + sharers - 1) / sharers),
                        static_cast<double>(flat.rent) / 100.0 + 1.0)
                << robot->name;
        }
    }
    EXPECT_GT(shared, 0U);
}

namespace {
// The housing trust: the organization of the housing sector. It owns every
// home on the market, and it owns a habitat site (Construction.cpp), which is
// why the property market can reach a half-built tower at all.
sim::EntityId HousingTrust(const sim::WorldState& state) {
    for (const sim::Organization& organization : state.economy.organizations) {
        if (organization.sector == sim::Sector::Housing) {
            return organization.id;
        }
    }
    return {};
}

// A state written by hand loads as a world; the assertion is what keeps a
// setup that does not validate from reading as a passing test.
sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << world.error();
    return std::move(*world);
}

// True when `room` is one of the rooms of `building`; an invalid room id
// answers false.
bool InBuilding(const sim::WorldState& state, sim::EntityId building, sim::EntityId room) {
    for (const sim::Building& each : state.city.buildings) {
        if (each.id != building) {
            continue;
        }
        return std::ranges::any_of(
            each.rooms, [room](const sim::Room& held) { return held.id == room; });
    }
    return false;
}

// A habitat building with a home nobody lives in, and that home.
std::pair<sim::EntityId, sim::EntityId> HabitatAndVacantHome(const sim::WorldState& state) {
    std::set<std::uint64_t> homes;
    for (const sim::Robot& robot : state.robots) {
        homes.insert(robot.apartment.value);
    }
    for (const sim::Building& building : state.city.buildings) {
        if (building.kind != sim::BuildingKind::Habitat) {
            continue;
        }
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Apartment && !homes.contains(room.id.value)) {
                return {building.id, room.id};
            }
        }
    }
    return {};
}

// Puts a building on a site: a project raises it for `nights` more nights,
// owned by `owner`. The cities these tests write have no project yet - the
// shortage that starts one is read off seven saved days - so the list stays
// sorted by building id, as validation asks.
void Raise(sim::WorldState& state, sim::EntityId building, sim::EntityId owner,
           std::uint32_t nights) {
    state.projects.push_back({
        .building = building,
        .owner = owner,
        .daysLeft = nights,
        .floorsDone = 1,
    });
}

// The rent `RentFor` (Units.cpp) reads a home at: its daily rent under the
// saved market percent of its class.
std::int64_t RentPrice(const sim::WorldState& state, const sim::Room& room) {
    const std::size_t kind = static_cast<std::size_t>(room.apartmentClass);
    if (kind < 2) {
        return static_cast<std::int64_t>(room.rent);
    }
    return std::max<std::int64_t>(1, static_cast<std::int64_t>(room.rent) *
                                        state.economy.rentPercent.at(kind - 2) / 100);
}
}  // namespace

// A home a robot buys is a finished one: the mortgage market of `TradeProperty`
// (Property.cpp) skips the apartments of a building a project is raising, the
// way `ReviewHomes` (step D2c) and a newcomer's choice of home (D2c2) do.
TEST(Housing, BuyersSkipSiteHomes) {
    sim::World start = sim::World::Generate({.seed = 5, .robots = 1000});
    start.RunFor(sim::kMinutesPerDay);
    sim::WorldState state = start.State();
    const sim::EntityId trust = HousingTrust(state);
    ASSERT_TRUE(trust.IsValid());
    const auto [site, free] = HabitatAndVacantHome(state);
    ASSERT_TRUE(site.IsValid()) << "the city has a habitat with a free home";
    ASSERT_TRUE(free.IsValid()) << "that habitat has a home nobody lives in";
    Raise(state, site, trust, 30);  // Still going up for every night below.
    // The site's free homes one place there are become the dearest such homes
    // in the city, a hair above the dearest finished one, so a robot that can
    // afford one buys there: with the skip out, the market filling up over
    // these nights means this building is bought into.
    std::int64_t dearest = 0;
    for (const sim::Building& building : state.city.buildings) {
        if (building.id == site) {
            continue;
        }
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Apartment &&
                sim::Sleeps(room.apartmentClass) == 1 && room.owner == trust) {
                dearest = std::max(dearest, RentPrice(state, room));
            }
        }
    }
    for (sim::Building& building : state.city.buildings) {
        if (building.id != site) {
            continue;
        }
        std::set<std::uint64_t> lived;
        for (const sim::Robot& robot : state.robots) {
            lived.insert(robot.apartment.value);
        }
        for (sim::Room& room : building.rooms) {
            if (room.kind != sim::RoomKind::Apartment || sim::Sleeps(room.apartmentClass) != 1 ||
                lived.contains(room.id.value)) {
                continue;
            }
            const std::size_t kind = static_cast<std::size_t>(room.apartmentClass);
            const std::int64_t percent = kind < 2 ? 1 : state.economy.rentPercent.at(kind - 2);
            room.rent = static_cast<std::uint32_t>((dearest + 5) * 100 / percent + 1);
        }
    }
    // Robots with plenty saved, so the market really is bought into: the
    // buy is a three per cent draw a night, and these nights must not run
    // out of buyers. Gangs are disabled so robbery cannot drain the savings.
    for (std::size_t index = 0; index < state.robots.size(); index += 10) {
        sim::SetCredits(state, state.robots[index], 20000);
    }
    state.gangs.clear();
    for (sim::Robot& robot : state.robots) {
        robot.gang = sim::EntityId{0};
    }
    // Who already lives there; nobody may move in while it goes up.
    std::set<std::uint64_t> before;
    for (const sim::Robot& robot : state.robots) {
        if (InBuilding(state, site, robot.apartment)) {
            before.insert(robot.id.value);
        }
    }
    sim::World world = Load(std::move(state));
    std::uint64_t sales = 0;
    world.SetEventSink([&](const sim::SimEvent& event) {
        if (event.kind == sim::EventKind::BoughtProperty) {
            ++sales;
        }
    });
    for (int night = 0; night < 20; ++night) {
        world.RunFor(sim::kMinutesPerDay);
    }
    // The market was bought into, and none of it onto the site.
    EXPECT_GT(sales, 0U) << "no robot bought a home in twenty nights";
    for (const sim::Robot& robot : world.State().robots) {
        EXPECT_TRUE(!InBuilding(world.State(), site, robot.apartment) ||
                    before.contains(robot.id.value))
            << "a robot bought into a building going up";
    }
    EXPECT_TRUE(sim::ValidateWorldState(world.State()));
}

// Task Z, step Z1: every building generation makes has at least one room - a
// habitat a home, a workplace a workspace or a venue. A tower of homes once
// laid out offices when its core fit nowhere, and malls made no rooms at all.
namespace {
std::vector<std::string> EmptyBuildings(std::uint64_t seed, std::uint32_t robots, bool habitatsOnly) {
    std::vector<std::string> empty;
    const sim::World world = sim::World::Generate({.seed = seed, .robots = robots});
    for (const sim::Building& building : world.State().city.buildings) {
        if (habitatsOnly && building.kind != sim::BuildingKind::Habitat) {
            continue;
        }
        const bool homes = std::ranges::any_of(building.rooms, [](const sim::Room& room) {
            return room.kind == sim::RoomKind::Apartment;
        });
        if (habitatsOnly ? !homes : building.rooms.empty()) {
            empty.push_back(building.name);
        }
    }
    return empty;
}
}  // namespace

// REQ-174
TEST(Housing, EveryGeneratedHabitatHasHomes) {
    for (const auto& [seed, robots] : {std::pair{1U, 3000U}, {2U, 3000U}, {3U, 3000U}, {1U, 10000U}}) {
        const auto empty = EmptyBuildings(seed, robots, true);
        EXPECT_TRUE(empty.empty()) << "seed " << seed << ", " << robots << " robots: " << empty.size()
                                   << " habitats without homes, the first " << (empty.empty() ? "" : empty.front());
    }
}

TEST(Housing, EveryGeneratedBuildingHasRooms) {
    for (const auto& [seed, robots] : {std::pair{1U, 3000U}, {2U, 3000U}, {3U, 3000U}, {1U, 10000U}}) {
        const auto empty = EmptyBuildings(seed, robots, false);
        EXPECT_TRUE(empty.empty()) << "seed " << seed << ", " << robots << " robots: " << empty.size()
                                   << " buildings without rooms, the first " << (empty.empty() ? "" : empty.front());
    }
}
