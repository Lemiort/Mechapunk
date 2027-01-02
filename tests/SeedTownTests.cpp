// The seed town (task K): one dormitory, one workshop and nothing else, on a
// small grid with no metro. A full city stays the default.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Settings.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace sim = mechapunk::sim;

namespace {
sim::City SeedTown(std::uint64_t seed, sim::CitySettings settings = {}) {
    settings.seedTown = 1;
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity({.residents = 30, .city = settings}, random, ids);
}

std::uint32_t Count(const sim::City& city, sim::RoomKind kind) {
    std::uint32_t count = 0;
    for (const sim::Building& building : city.buildings) {
        count += static_cast<std::uint32_t>(std::ranges::count_if(
            building.rooms, [&](const sim::Room& room) { return room.kind == kind; }));
    }
    return count;
}
}  // namespace

// REQ-044
// REQ-369
TEST(SeedTown, IsOneDormitoryOneWorkshopAndOneHospital) {
    const sim::City city = SeedTown(1);
    ASSERT_EQ(sim::BuildingsButCivic(city), 3U);
    EXPECT_EQ(std::ranges::count(city.buildings, sim::BuildingStyle::Hospital, &sim::Building::style), 1);
    EXPECT_EQ(Count(city, sim::RoomKind::RepairWard), 1U);
    EXPECT_EQ(Count(city, sim::RoomKind::Ward), 1U);
    EXPECT_EQ(std::ranges::count_if(city.buildings, [](const sim::Building& building) {
                  return building.kind == sim::BuildingKind::Habitat;
              }),
              1);
    EXPECT_EQ(std::ranges::count_if(city.buildings, [](const sim::Building& building) {
                  return building.kind == sim::BuildingKind::Workplace;
              }),
              2);
    EXPECT_TRUE(city.stations.empty());
    EXPECT_EQ(city.nodes.size(), 16U);
}

// REQ-044
TEST(SeedTown, HasTheRoomsAskedFor) {
    sim::CitySettings settings;
    settings.seedDormFloors = 6;
    settings.seedWorkspaces = 3;
    const sim::City city = SeedTown(2, settings);
    EXPECT_EQ(Count(city, sim::RoomKind::ChargingBay), 1U);
    EXPECT_EQ(Count(city, sim::RoomKind::Diner), 1U);
    // Six floors of dorm rooms, as many on each as the plan cuts (task
    // S5b): the seed dormitory's rooms read off the lab's dorm plan, so
    // the count is asked of the plan the town read rather than of the
    // plate, and the ground floor's beds are rooms too.
    const mechapunk::LabInterior interior = mechapunk::PlanInterior(
        mechapunk::HabitatPlanParams(
            city.buildings.at(3), std::array<std::uint16_t, 4>{40, 30, 20, 10}));
    std::uint32_t beds = 0;
    for (const mechapunk::LabFloorPlan& floorPlan : interior.floors) {
        for (const mechapunk::LabUnit& unit : floorPlan.units) {
            if (mechapunk::ClassOf(unit.kind) == sim::ApartmentClass::Dorm) {
                ++beds;
            }
        }
    }
    EXPECT_EQ(Count(city, sim::RoomKind::Apartment), beds);
    EXPECT_GE(beds, 6U * 6U);
    // The three asked workspaces (task S5c restatement, 2026-12-09): the
    // count used to be pinned at three - the room per drawn size, each size
    // kept as drawn - but the rooms now stand on the plan's open zones, so
    // what the town owes is coverage, not a count: the sizes were drawn 5 to
    // 10 and their sum is the jobs the height search sought, so the rooms
    // together hold at least three times the smallest size. A room's
    // capacity is its zone's places over the desk area (2 to 40), no longer
    // a drawn size.
    const sim::Building& workshop = city.buildings.at(4);
    ASSERT_EQ(workshop.kind, sim::BuildingKind::Workplace);
    std::uint32_t places = 0;
    for (const sim::Room& room : workshop.rooms) {
        if (room.kind != sim::RoomKind::Workspace) {
            continue;
        }
        EXPECT_GE(room.capacity, 2U) << room.name;
        EXPECT_LE(room.capacity, 40U) << room.name;
        places += room.capacity;
    }
    EXPECT_GE(places, 3U * static_cast<std::uint32_t>(settings.minWorkspaceSize));
    // Floors of homes plus the ground floor.
    EXPECT_EQ(city.buildings.at(3).floors, 7U);
    for (const sim::Building& building : city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Apartment) {
                EXPECT_EQ(room.apartmentClass, sim::ApartmentClass::Dorm);
            }
        }
    }
}

// REQ-044
TEST(SeedTown, ItsBuildingsStandOnTheLandAndTheRestStaysFree) {
    const sim::City city = SeedTown(3);
    // Generation writes no plots (task X, step X7c2): the land decides what
    // is free. City Hall, the station and the square come first; the town's three buildings stand on the street - each on a
    // frontage, at a different node, the dormitory in the middle and the
    // workshop next to it - and the land near a node no building stands on
    // stays free for the town's growth.
    ASSERT_EQ(city.buildings.size(), 6U);
    for (const sim::Building& building : city.buildings) {
        EXPECT_TRUE(building.frontage.IsSet()) << building.name;
    }
    EXPECT_NE(city.buildings[3].entrance.value, city.buildings[4].entrance.value);
    const sim::LandMap land = sim::LandOf(city);
    EXPECT_TRUE(sim::FindFrontage(city, land, sim::NodeId{0}, 26, 22, 2).has_value())
        << "the land near the first node stays free";
}

TEST(SeedTown, SameSeedSameTown) {
    const sim::City first = SeedTown(4);
    const sim::City second = SeedTown(4);
    ASSERT_EQ(first.buildings.size(), second.buildings.size());
    for (std::size_t index = 0; index < first.buildings.size(); ++index) {
        EXPECT_EQ(first.buildings[index].name, second.buildings[index].name);
        EXPECT_EQ(first.buildings[index].rooms.size(), second.buildings[index].rooms.size());
    }
    EXPECT_EQ(first.edges.size(), second.edges.size());
}

// REQ-055
TEST(SeedTown, AFullCityIsStillTheDefault) {
    EXPECT_EQ(sim::CitySettings{}.seedTown, 0);
    sim::Pcg32 random = sim::Pcg32::FromSeed(5);
    sim::EntityIdAllocator ids;
    const sim::City city = sim::GenerateCity({.residents = 100}, random, ids);
    EXPECT_GT(sim::BuildingsButCivic(city), 3U);
    EXPECT_FALSE(city.stations.empty());
}

// A seed town of 30 robots runs for twenty days, valid after every day. The
// town's workshops cover its robots, so every robot starts with a workplace.
// REQ-045
TEST(SeedTown, RunsTwentyDaysValid) {
    for (const std::uint64_t seed : {1U, 2U, 3U}) {
        sim::SimSettings settings;
        settings.city.seedTown = 1;
        sim::World world =
            sim::World::Generate({.seed = seed, .robots = 30, .settings = settings});
        ASSERT_EQ(world.State().robots.size(), 30U);
        // The workshops cover the town (task S5c): the seed workshop holds
        // forty seats against the town's thirty robots, so every robot starts
        // with a workplace rather than a few starting out of work as the old
        // room count assumed (2026-12-09). Coverage, not a room count (step
        // S5c): all three seeds give every robot a workplace at the start.
        EXPECT_TRUE(std::ranges::all_of(world.State().robots, [](const sim::Robot& robot) {
            return robot.workspace.IsValid();
        })) << "seed " << seed;
        EXPECT_TRUE(sim::ValidateWorldState(world.State()));
        for (int day = 1; day <= 20; ++day) {
            world.RunFor(sim::kMinutesPerDay);
            ASSERT_TRUE(sim::ValidateWorldState(world.State()))
                << "seed " << seed << " day " << day;
        }
        EXPECT_EQ(world.State().robots.size(), 30U);
    }
}

namespace {
std::int64_t RichRobots(const sim::World& world, std::int64_t usualMaximum) {
    return std::ranges::count_if(world.State().robots, [&](const sim::Robot& robot) {
        return robot.credits > usualMaximum;
    });
}
}  // namespace

// Poor to rich (task K, step K4): about richPercent of the robots start with
// richMultiplier times the usual credits; with the spread off nobody does.
// REQ-046
TEST(SeedTown, WealthSpreadMakesSomeRobotsRich) {
    sim::SimSettings settings;
    const std::int64_t usualMaximum = settings.population.maxStartingCredits;
    const sim::World plain =
        sim::World::Generate({.seed = 6, .robots = 1000, .settings = settings});
    EXPECT_EQ(RichRobots(plain, usualMaximum), 0);

    settings.population.wealthSpread = 1;
    const sim::World spread =
        sim::World::Generate({.seed = 6, .robots = 1000, .settings = settings});
    const std::int64_t rich = RichRobots(spread, usualMaximum);
    EXPECT_GT(rich, 60);   // Ten percent of a thousand, with margin.
    EXPECT_LT(rich, 140);
    // The same seed gives the same city.
    const sim::World again =
        sim::World::Generate({.seed = 6, .robots = 1000, .settings = settings});
    EXPECT_EQ(RichRobots(again, usualMaximum), rich);
}

// Newcomers bring savings the same way: with every robot rich and the
// multiplier at 50, each arrival's savings are 50 times the fixed draw.
// REQ-046
TEST(SeedTown, RichNewcomersBringMoreSavings) {
    for (const bool spread : {false, true}) {
        sim::SimSettings settings;
        ASSERT_TRUE(sim::ApplySetting(settings, "population.maxNewcomerCredits", 100));
        ASSERT_TRUE(sim::ApplySetting(settings, "population.minNewcomerCredits", 100));
        ASSERT_TRUE(sim::ApplySetting(settings, "population.wealthSpread", spread ? 1 : 0));
        ASSERT_TRUE(sim::ApplySetting(settings, "population.richPercent", 100));
        ASSERT_TRUE(sim::ApplySetting(settings, "population.richMultiplier", 50));
        sim::WorldState state =
            sim::World::Generate({.seed = 7, .robots = 100, .settings = settings}).State();
        // A hand-written wear caps the head and the torso the way the game caps
        // them wherever wear grows (step L3a): they come to 1, the next midnight
        // lands them on 0, and step L2b6 refuses a state that skips the cap.
        for (std::size_t index = 0; index < 10; ++index) {
            state.robots[index].wear = sim::kMaxWear - 1;
            sim::CapBody(state.robots[index]);
        }
        const std::size_t emissionsBefore = state.economy.emissions.size();
        auto world = sim::World::FromState(std::move(state));
        ASSERT_TRUE(world.has_value()) << world.error();
        world->RunFor(2 * sim::kMinutesPerDay);
        std::vector<std::int64_t> savings;
        const auto& emissions = world->State().economy.emissions;
        for (std::size_t index = emissionsBefore; index < emissions.size(); ++index) {
            if (emissions[index].reason == sim::EmissionReason::NewcomerSavings) {
                savings.push_back(emissions[index].amount);
            }
        }
        ASSERT_FALSE(savings.empty()) << "nobody arrived";
        for (const std::int64_t amount : savings) {
            EXPECT_EQ(amount, spread ? 5000 : 100);
        }
    }
}

// The smallest economy that adds up (task K, step K5): one bank, a trust, City
// Hall and the corporations that own the town's rooms; their capital is bought
// as shares by robots, and the central bank lends what a bank still lacks.
// REQ-047
TEST(SeedTown, SmallestEconomyAddsUp) {
    sim::SimSettings settings;
    settings.city.seedTown = 1;
    settings.population.wealthSpread = 1;
    sim::World world =
        sim::World::Generate({.seed = 1, .robots = 30, .settings = settings});
    const auto check = [&](const char* when) {
        const sim::WorldState& state = world.State();
        EXPECT_TRUE(sim::ValidateEconomy(state)) << when;
        EXPECT_EQ(std::ranges::count_if(state.economy.organizations,
                                        [](const sim::Organization& organization) {
                                            return organization.kind ==
                                                   sim::OrganizationKind::Bank;
                                        }),
                  1)
            << when;
        for (const sim::Building& building : state.city.buildings) {
            for (const sim::Room& room : building.rooms) {
                EXPECT_TRUE(room.owner.IsValid()) << room.name << " " << when;
            }
        }
        for (const sim::Organization& organization : state.economy.organizations) {
            if (organization.kind != sim::OrganizationKind::Corporation &&
                organization.kind != sim::OrganizationKind::Bank) {
                continue;
            }
            // The seed town's bank holds a single shareholder robot, and a
            // robot that dies without a living friend hands its shares to its
            // bank - which does not own itself, so `Bequeath` retires them
            // (task K). Once the workspaces came from the plan (task S5c)
            // seed 1's bank shareholder died within the twenty days (as seed
            // 2's did; seed 3's lived), leaving the bank with no owners while
            // the economy still balanced (2026-12-09). A bank is therefore
            // not required to have owners here; the corporations still are.
            if (organization.kind != sim::OrganizationKind::Bank) {
                EXPECT_FALSE(organization.owners.empty())
                    << organization.name << " " << when;
            }
            for (const sim::Share& share : organization.owners) {
                if (organization.sector == sim::Sector::Industry ||
                    organization.sector == sim::Sector::Venues ||
                    organization.kind == sim::OrganizationKind::Bank) {
                    // The share is owned by a robot, or held by a bank as the
                    // heir of a robot that died without a friend (`Bequeath`,
                    // task K): a robot's bank inherits its shares when no
                    // living friend takes them. Once the workspaces came from
                    // the plan (task S5c) seed 1's town bank held the shares
                    // of scrapped robots over its 20 days (2026-12-09), so a
                    // bank counts as an owner here too.
                    const bool ownedByRobot = std::ranges::any_of(
                        state.robots,
                        [&](const sim::Robot& robot) { return robot.id == share.owner; });
                    const bool heldByBank = std::ranges::any_of(
                        state.economy.organizations,
                        [&](const sim::Organization& each) {
                            return each.kind == sim::OrganizationKind::Bank &&
                                   each.id == share.owner;
                        });
                    EXPECT_TRUE(ownedByRobot || heldByBank)
                        << organization.name << " is owned by a robot or its bank "
                        << when;
                }
            }
        }
    };
    check("on day 0");
    world.RunFor(20 * sim::kMinutesPerDay);
    check("after 20 days");
    std::int64_t wages = 0;
    for (std::size_t day = 0; day < 7 && day < world.State().history.size(); ++day) {
        wages += world.State().history[day].counted.wages;
    }
    EXPECT_GT(wages, 0) << "the town paid no wages in its first week";
}

// The beds rule (task K, step K6): with every dorm bed taken for two nights the
// city raises a dormitory, on its own, of dorm rooms on every floor.
// REQ-048
TEST(SeedTown, FullDormsRaiseADormitory) {
    sim::SimSettings settings;
    settings.city.seedTown = 1;
    // Three floors of dorm rooms, the plan's 33 beds (task S5b): the plate
    // held 24, one per robot, and the plan's dorm cuts a few fewer - so the
    // town runs 30 robots, 30 of the 33 beds lived in, the last night's
    // ninth part free under the 10 per cent the rule reads.
    settings.city.seedDormFloors = 3;
    settings.construction.streakNights = 2;
    settings.construction.freeBedsPercent = 10;
    sim::World world =
        sim::World::Generate({.seed = 1, .robots = 30, .settings = settings});
    const sim::Building* dormitory = nullptr;
    for (int night = 0; night < 3 && dormitory == nullptr; ++night) {
        world.RunFor(sim::kMinutesPerDay);
        for (const sim::Project& project : world.State().projects) {
            for (const sim::Building& building : world.State().city.buildings) {
                if (building.id == project.building && building.name.starts_with("Dormitory")) {
                    dormitory = &building;
                }
            }
        }
    }
    ASSERT_NE(dormitory, nullptr) << "no dormitory site within three nights";
    // Let it finish: every home on its floors is a dorm room.
    world.RunFor(10 * sim::kMinutesPerDay);
    for (const sim::Building& building : world.State().city.buildings) {
        if (building.id != dormitory->id) {
            continue;
        }
        std::uint32_t beds = 0;
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Apartment) {
                EXPECT_EQ(room.apartmentClass, sim::ApartmentClass::Dorm);
                beds += room.capacity;
            }
        }
        EXPECT_GE(beds, 12U);
    }
    EXPECT_TRUE(sim::ValidateWorldState(world.State()));
}

// Immigration (task K, step K7): robots arrive while a dorm bed and a job are
// free, and never more robots than beds.
// REQ-049
TEST(SeedTown, ImmigrantsArriveWhileThereIsRoom) {
    for (const bool immigration : {false, true}) {
        sim::SimSettings settings;
        settings.city.seedTown = 1;
        settings.city.seedWorkspaces = 4;
        settings.population.immigration = immigration ? 1 : 0;
        sim::World world =
            sim::World::Generate({.seed = 1, .robots = 10, .settings = settings});
        // The beds the town has tonight: its lodgers make homes short, so it
        // raises a hab block within the fortnight.
        const auto bedsNow = [&world] {
            std::uint32_t beds = 0;
            for (const sim::Building& building : world.State().city.buildings) {
                for (const sim::Room& room : building.rooms) {
                    if (room.kind == sim::RoomKind::Apartment) {
                        beds += room.capacity;
                    }
                }
            }
            return beds;
        };
        std::size_t before = world.State().robots.size();
        std::size_t largest = 0;
        for (int night = 0; night < 15; ++night) {
            world.RunFor(sim::kMinutesPerDay);
            // With those chosen this midnight, who come by the day's trains.
            const std::size_t now = world.State().robots.size() + world.State().expected.size();
            if (immigration && night == 0) {
                EXPECT_GT(now, before) << "nobody arrived the first night";
            }
            EXPECT_LE(now, bedsNow()) << "more robots than beds";
            largest = std::max(largest, now);
        }
        if (immigration) {
            EXPECT_GT(largest, 10U);
        } else {
            EXPECT_LE(largest, 11U);  // Only replacements.
        }
        EXPECT_TRUE(sim::ValidateWorldState(world.State()));
    }
}

// A seed town grows (task K, step K8): 120 days with the town's rules on.
namespace {
sim::SimSettings GrowingTown() {
    sim::SimSettings settings;
    settings.city.seedTown = 1;
    settings.population.wealthSpread = 1;
    settings.population.immigration = 1;
    settings.construction.streakNights = 2;
    settings.construction.freeBedsPercent = 10;
    return settings;
}
}  // namespace

TEST(SeedTown, GrowsInAHundredTwentyDays) {
    sim::World world =
        sim::World::Generate({.seed = 1, .robots = 30, .settings = GrowingTown()});
    for (int day = 1; day <= 120; ++day) {
        world.RunFor(sim::kMinutesPerDay);
        if (day % 20 == 0) {
            ASSERT_TRUE(sim::ValidateWorldState(world.State())) << "day " << day;
        }
    }
    const sim::WorldState& state = world.State();
    EXPECT_GT(sim::BuildingsButCivic(state.city), 5U);
    EXPECT_GT(state.robots.size(), 60U);
    for (const sim::Robot& robot : state.robots) {
        EXPECT_TRUE(robot.apartment.IsValid()) << robot.name << " has no bed";
    }
    EXPECT_TRUE(sim::ValidateEconomy(state));
    EXPECT_TRUE(sim::ValidateWorldState(state));
}
