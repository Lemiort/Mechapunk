// City-level rules on staged scenes (task Z, step Z6): what construction
// raises and when. Every test runs on seeds 1 to 10.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <cstdint>
#include <vector>

#include "Staged.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

// A town of four studio homes, \`tenants\` of them let, a dorm with beds to
// spare and a job for everyone, run for \`nights\` midnights.
sim::World TownOfStudios(std::uint64_t seed, int tenants, sim::Tick nights) {
    staged::Stage stage(seed);
    const sim::EntityId office = stage.Workspace(10);
    stage.Home(10, sim::ApartmentClass::Dorm);
    for (int home = 0; home != 4; ++home) {
        const sim::EntityId studio = stage.Home(1, sim::ApartmentClass::Studio);
        if (home < tenants) {
            stage.Robot({.home = studio, .job = office, .credits = 2000});
        }
    }
    sim::World world = stage.Build();
    world.RunFor((nights * sim::kMinutesPerDay) + 60);
    return world;
}

bool RaisedAHabitat(const sim::World& world) {
    return std::ranges::any_of(world.State().projects, [&](const sim::Project& project) {
        return project.reason == sim::ProjectReason::HomesShort;
    });
}

}  // namespace

// Half the market's homes stand empty, over the quarter the rule wants, so
// a fortnight raises nothing.
TEST(StagedCity, HomesNotShortRaisesNoHabitat) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        const sim::World world = TownOfStudios(seed, 2, 14);
        EXPECT_FALSE(RaisedAHabitat(world));
        EXPECT_TRUE(world.State().projects.empty());
    });
}

// Every home let for \`construction.streakNights\` nights running: homes are
// short, and the housing trust starts a habitat the next midnight.
TEST(StagedCity, HomesShortForAStreakRaisesAHabitat) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        const auto streak = sim::SimSettings{}.construction.streakNights;
        const sim::World world = TownOfStudios(seed, 4, static_cast<sim::Tick>(streak) + 1);
        EXPECT_TRUE(RaisedAHabitat(world));
    });
}

// Market homes standing mostly empty: the rents of their classes fall night
// by night, while the dorm rent the housing office set stays where it was.
TEST(StagedCity, RentsFallWhileHomesStandEmpty) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        staged::Stage stage(seed);
        const sim::EntityId office = stage.Workspace(10);
        const sim::EntityId dorm = stage.Home(10, sim::ApartmentClass::Dorm);
        for (int home = 0; home != 4; ++home) {
            stage.Home(1, sim::ApartmentClass::Studio);
            stage.Home(2, sim::ApartmentClass::OneBedroom);
        }
        for (int robot = 0; robot != 6; ++robot) {
            stage.Robot({.home = dorm, .job = office});
        }
        sim::World world = stage.Build();
        world.RunFor((5 * sim::kMinutesPerDay) + 60);
        const sim::WorldState& state = world.State();
        ASSERT_EQ(state.history.size(), 5U);
        EXPECT_LT(state.economy.rentPercent[0], 100) << "studios";
        EXPECT_LT(state.economy.rentPercent[1], 100) << "one-bedroom flats";
        EXPECT_LT(state.history.back().averageRent[1], state.history.front().averageRent[1]);
        EXPECT_EQ(state.history.back().averageRent[0], state.history.front().averageRent[0]);
    });
}

// A town founds a bank the night its robots outnumber
// \`economy.robotsPerBank\` to a bank: robots with savings to spare buy its
// shares, so it has owners who paid, and the money still adds up.
TEST(StagedCity, ATownFoundsABankWhenRobotsOutnumberThem) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        sim::SimSettings settings;
        settings.city.seedTown = 1;  // One bank to start with.
        settings.economy.robotsPerBank = 4;
        staged::Stage stage(seed, sim::kMinutesPerDay - 10, settings);
        const sim::EntityId office = stage.Workspace(10);
        const sim::EntityId dorm = stage.Home(10, sim::ApartmentClass::Dorm);
        for (int robot = 0; robot != 6; ++robot) {
            stage.Robot({.home = dorm, .job = office, .credits = 3000});
        }
        sim::World world = stage.Build();
        const auto banks = [&] {
            return std::ranges::count_if(world.State().economy.organizations,
                                         [](const sim::Organization& organization) {
                                             return organization.kind == sim::OrganizationKind::Bank;
                                         });
        };
        ASSERT_EQ(banks(), 1);
        const staged::Recorder log(world);
        world.RunFor(20);
        EXPECT_EQ(banks(), 2);
        EXPECT_EQ(log.Count(sim::EventKind::BankFounded), 1U);
        for (const sim::Organization& organization : world.State().economy.organizations) {
            if (organization.kind == sim::OrganizationKind::Bank) {
                EXPECT_FALSE(organization.owners.empty()) << organization.name;
            }
        }
        EXPECT_TRUE(sim::ValidateEconomy(world.State()).has_value());
    });
}

namespace {

bool Remembers(const sim::Robot& robot, sim::MemoryKind kind) {
    return std::ranges::any_of(robot.memories,
                               [&](const sim::Memory& memory) { return memory.kind == kind; });
}

}  // namespace

// A redevelopment demolition moves a home out before it comes down (task
// S7b). A habitat with two tenants upstairs and a shop on its ground floor is
// marked with a Demolish project at 23:00: at midnight the tenants are moved
// to the free flats next door and walk there, the shop closes and its worker
// is laid off; when the notice runs out nobody lives in the building, and the
// city stays valid and saves.
TEST(StagedCity, ARedevelopmentMovesAHomeOutBeforeItComesDown) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        const sim::Tick start = sim::kMinutesPerDay - 60;
        staged::Stage stage(seed, start);
        const sim::EntityId office = stage.Workspace(10);
        const sim::EntityId dorm = stage.Home(4, sim::ApartmentClass::Dorm);
        const sim::EntityId shop = stage.Venue(sim::RoomKind::Shop);
        // The block to come down: the shop's building, with a flat above it.
        const sim::EntityId flat = stage.AddRoom(
            shop, {.name = "Flat", .kind = sim::RoomKind::Apartment, .floor = 1, .capacity = 2,
                   .rent = 40, .apartmentClass = sim::ApartmentClass::OneBedroom});
        stage.Home(2, sim::ApartmentClass::OneBedroom);
        stage.Home(2, sim::ApartmentClass::OneBedroom);
        const sim::Tick midnight = sim::kMinutesPerDay;
        std::vector<sim::EntityId> tenants;
        for (int tenant = 0; tenant != 2; ++tenant) {
            // No money and no debt, so no other move-out path fires.
            tenants.push_back(
                stage.Robot({.home = flat, .job = office, .holdUntil = midnight, .credits = 0}));
        }
        const sim::EntityId clerk = stage.Robot({.home = dorm, .job = shop, .holdUntil = midnight});
        sim::WorldState state = stage.Build().State();

        const auto shopBuilding = std::ranges::find_if(state.city.buildings, [&](const sim::Building& b) {
            return std::ranges::any_of(b.rooms, [&](const sim::Room& room) { return room.id == shop; });
        });
        const auto utilities = std::ranges::find(state.economy.organizations, sim::Sector::Utilities,
                                                 &sim::Organization::sector);
        ASSERT_NE(utilities, state.economy.organizations.end());
        const auto notice = static_cast<std::uint32_t>(state.settings.construction.noticeNights);
        ASSERT_GE(notice, 1U);
        state.projects.push_back({.building = shopBuilding->id,
                                  .owner = utilities->id,
                                  .daysLeft = 1,
                                  .reason = sim::ProjectReason::Redevelopment,
                                  .kind = sim::ProjectKind::Demolish,
                                  .noticeLeft = notice});
        auto loaded = sim::World::FromState(std::move(state));
        ASSERT_TRUE(loaded.has_value()) << loaded.error();
        sim::World world = std::move(*loaded);

        world.RunFor(midnight - start);
        for (const sim::EntityId id : tenants) {
            const sim::Robot& tenant = *world.FindRobot(id);
            EXPECT_NE(tenant.apartment, flat) << "tenant " << id.value << " still lives there";
            EXPECT_TRUE(Remembers(tenant, sim::MemoryKind::Evicted));
            // Walked, not jumped: it sets off for its new home at the midnight.
            EXPECT_EQ(tenant.activity, sim::RobotActivity::Walking);
            EXPECT_EQ(tenant.destination, tenant.apartment);
            EXPECT_FALSE(tenant.route.empty());
            EXPECT_EQ(tenant.departedAt, midnight);
        }
        EXPECT_EQ(world.Rooms().Find(shop)->room->kind, sim::RoomKind::VacantStore);
        const sim::Robot& laidOff = *world.FindRobot(clerk);
        EXPECT_TRUE(Remembers(laidOff, sim::MemoryKind::LostJob));
        EXPECT_FALSE(laidOff.workspace.IsValid());

        world.RunFor(notice * sim::kMinutesPerDay);
        for (const sim::Robot& robot : world.State().robots) {
            EXPECT_NE(robot.apartment, flat);
        }
        const auto valid = sim::ValidateWorldState(world.State());
        EXPECT_TRUE(valid.has_value()) << (valid ? "" : valid.error());
        const auto json = sim::SerializeWorld(world.State());
        ASSERT_TRUE(json.has_value());
        EXPECT_TRUE(sim::DeserializeWorld(*json).has_value());
    });
}

// A demolition closes a workplace's workspace and lays its staff off in the
// same midnight pass (task AI): a 09:00-17:00 workplace with two employed
// robots and a Demolish project with no notice left - the `UnitClosed` event
// names the room, the staff lose the workplace, the floors come down the
// same night and the city stays valid and saves. (The `LostJob` memory the
// layoff makes names the room and `takeFloors` takes it with the room;
// `Redevelopment` as the reason would start the new site - AI4's story.)
// REQ-227
TEST(StagedCity, ADemolitionClosesAWorkplaceAndLaysItsStaffOff) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        const sim::Tick start = sim::kMinutesPerDay - 60;
        staged::Stage stage(seed, start);
        const sim::EntityId office = stage.Workspace(10);
        const sim::EntityId dorm = stage.Home(4, sim::ApartmentClass::Dorm);
        const sim::Tick midnight = sim::kMinutesPerDay;
        std::vector<sim::EntityId> staff;
        for (int worker = 0; worker != 2; ++worker) {
            // Held at home until the midnight, resting: nobody is busy there.
            staff.push_back(stage.Robot({.home = dorm, .job = office, .holdUntil = midnight}));
        }
        sim::WorldState state = stage.Build().State();

        const auto officeBuilding = std::ranges::find_if(state.city.buildings, [&](const sim::Building& b) {
            return std::ranges::any_of(b.rooms, [&](const sim::Room& room) { return room.id == office; });
        });
        const sim::EntityId officeId = officeBuilding->id;
        const auto utilities = std::ranges::find(state.economy.organizations, sim::Sector::Utilities,
                                                 &sim::Organization::sector);
        ASSERT_NE(utilities, state.economy.organizations.end());
        state.projects.push_back({.building = officeId,
                                  .owner = utilities->id,
                                  .daysLeft = 1,
                                  .reason = sim::ProjectReason::JobsShort,
                                  .kind = sim::ProjectKind::Demolish});
        auto loaded = sim::World::FromState(std::move(state));
        ASSERT_TRUE(loaded.has_value()) << loaded.error();
        sim::World world = std::move(*loaded);

        const staged::Recorder log(world);
        world.RunFor(midnight - start);
        const auto closed = std::ranges::find_if(log.Events(), [](const sim::SimEvent& event) {
            return event.kind == sim::EventKind::UnitClosed;
        });
        ASSERT_NE(closed, log.Events().end()) << "the workspace never closed";
        EXPECT_EQ(closed->room, office);
        EXPECT_EQ(closed->change, static_cast<std::int32_t>(sim::RoomKind::Workspace));
        for (const sim::EntityId id : staff) {
            const sim::Robot& worker = *world.FindRobot(id);
            EXPECT_FALSE(worker.workspace.IsValid()) << "staff " << id.value << " still works there";
        }
        // The building and the project are gone: the notice had run. The id
        // is read before the move - the pointer into `state` dangles after.
        EXPECT_TRUE(std::ranges::none_of(world.State().city.buildings,
                                         [&](const sim::Building& b) { return b.id == officeId; }));
        EXPECT_TRUE(world.State().projects.empty());
        const auto valid = sim::ValidateWorldState(world.State());
        EXPECT_TRUE(valid.has_value()) << (valid ? "" : valid.error());
        const auto json = sim::SerializeWorld(world.State());
        ASSERT_TRUE(json.has_value());
        EXPECT_TRUE(sim::DeserializeWorld(*json).has_value());
    });
}

namespace {

// A town short of homes and of jobs for a streak, its buildings at the west
// end of a long street with empty land either side of its middle; returns the
// habitat and the workplace sites it raised (null if it raised none).
struct Sites {
    sim::City city;
    const sim::Building* habitat{};
    const sim::Building* workplace{};
};

Sites ShortOfHomesAndJobs(std::uint64_t seed, std::int64_t zoning) {
    sim::SimSettings settings;
    settings.construction.zoning = zoning;
    staged::Stage stage(seed, 0, settings);
    const sim::EntityId office = stage.Workspace(2);
    stage.Home(10, sim::ApartmentClass::Dorm);
    std::vector<sim::EntityId> studios;
    for (int home = 0; home != 4; ++home) {
        studios.push_back(stage.Home(1, sim::ApartmentClass::Studio));
    }
    // Ten street nodes, so their middle falls between two of them.
    stage.Skip(5);
    // The street's far end: a dorm, so it offers no jobs to the jobless.
    stage.Home(4, sim::ApartmentClass::Dorm);
    for (std::size_t robot = 0; robot != studios.size(); ++robot) {
        // Two of the four have jobs: half the town out of work.
        stage.Robot({.home = studios[robot], .job = robot < 2 ? office : sim::EntityId{},
                     .credits = 5000});
    }
    sim::World world = stage.Build();
    const std::size_t stood = world.State().city.buildings.size();
    const auto streak = static_cast<sim::Tick>(settings.construction.streakNights);
    world.RunFor(((streak + 1) * sim::kMinutesPerDay) + 60);
    Sites sites{.city = world.State().city};
    // A low workplace may be done already, so the buildings tell, not the projects.
    for (std::size_t index = stood; index < sites.city.buildings.size(); ++index) {
        const sim::Building& building = sites.city.buildings[index];
        (building.kind == sim::BuildingKind::Habitat ? sites.habitat : sites.workplace) = &building;
    }
    return sites;
}

}  // namespace

// Zoning (construction.zoning): a town raises its homes west of its middle and
// its workplaces east of it, so its robots commute across it. With zoning off
// both search the crossings nearest the middle first, so each stands on a
// street from one of them: its entrance, the street's nearer end, is at most
// a block (200 m) past the crossing (100 m from the middle). The street's
// middle falls between two crossings, so the zoned sides are strict.
TEST(StagedCity, ZoningKeepsHomesAndWorkApart) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        const Sites zoned = ShortOfHomesAndJobs(seed, 1);
        ASSERT_NE(zoned.habitat, nullptr);
        ASSERT_NE(zoned.workplace, nullptr);
        const sim::Zoning middle = sim::ZoningOf(zoned.city);
        const auto x = [](const Sites& sites, const sim::Building* building) {
            return static_cast<std::int64_t>(sites.city.nodes[building->entrance.value].x);
        };
        EXPECT_LT(x(zoned, zoned.habitat), middle.x);
        EXPECT_GT(x(zoned, zoned.workplace), middle.x);

        const Sites mixed = ShortOfHomesAndJobs(seed, 0);
        ASSERT_NE(mixed.habitat, nullptr);
        ASSERT_NE(mixed.workplace, nullptr);
        EXPECT_LE(std::abs(x(mixed, mixed.habitat) - middle.x), 300);
        EXPECT_LE(std::abs(x(mixed, mixed.workplace) - middle.x), 300);
    });
}

// Owing too much rent gets a robot evicted to the cheapest free home there
// is - a dorm bed here, not the dearer free flat - with its debt written off
// and the eviction remembered (CareersHomes.cpp).
TEST(StagedCity, DebtorsAreEvictedToTheCheapestFreeHome) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        staged::Stage stage(seed, sim::kMinutesPerDay - 60);
        const sim::EntityId studio = stage.Home(1, sim::ApartmentClass::Studio, 40);
        const sim::EntityId dorm = stage.Home(4, sim::ApartmentClass::Dorm, 5);
        stage.Home(1, sim::ApartmentClass::TwoBedroom, 90);
        const sim::EntityId debtor = stage.Robot({.home = studio, .credits = 0});
        stage.RobotOf(debtor).rentOwed = 10000;
        sim::World world = stage.Build();
        world.RunFor(90);  // Past midnight and the walk to the new place.
        const sim::Robot& after = *world.FindRobot(debtor);
        EXPECT_EQ(after.apartment, dorm);
        EXPECT_EQ(after.rentOwed, 0);
        EXPECT_TRUE(std::ranges::any_of(after.memories, [](const sim::Memory& memory) {
            return memory.kind == sim::MemoryKind::Evicted;
        }));
        EXPECT_TRUE(sim::ValidateWorldState(world.State()).has_value());
    });
}

// Robots hate dorms (CareersHomes.cpp): a lodger who can pay for an apartment
// a while moves into one the first night, though the town's robots otherwise
// never move up (no dice, no savings enough); one who cannot stays put.
TEST(StagedCity, DormLodgersMoveOutTheFirstNightTheyCanPay) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        sim::SimSettings settings;
        settings.careers.moveUpPercent = 0;
        settings.careers.moveUpSavings = 50000;
        staged::Stage stage(seed, sim::kMinutesPerDay - 60, settings);
        const sim::EntityId office = stage.Workspace(4);
        const sim::EntityId dorm = stage.Home(4, sim::ApartmentClass::Dorm);
        const sim::EntityId studio = stage.Home(1, sim::ApartmentClass::Studio);
        const sim::EntityId saver = stage.Robot({.home = dorm, .job = office, .credits = 20000});
        const sim::EntityId broke = stage.Robot({.home = dorm, .job = office, .credits = 1});
        sim::World world = stage.Build();
        world.RunFor(61);  // Just past midnight.
        EXPECT_EQ(world.FindRobot(saver)->apartment, studio);
        EXPECT_EQ(world.FindRobot(broke)->apartment, dorm);
        EXPECT_TRUE(sim::ValidateWorldState(world.State()).has_value());
    });
}

// Every dorm lodger wants an apartment, so a town counts them when it asks
// whether it is short of homes: here three of four studios stand empty, but
// ten lodgers too poor to rent one yet are waiting, and the town raises a hab
// block - market homes, not another dormitory (its dorm has beds to spare).
TEST(StagedCity, ATownRaisesHomesForItsDormLodgers) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        sim::SimSettings settings;
        staged::Stage stage(seed, 0, settings);
        const sim::EntityId office = stage.Workspace(12);
        const sim::EntityId dorm = stage.Home(20, sim::ApartmentClass::Dorm);
        std::vector<sim::EntityId> studios;
        for (int home = 0; home != 4; ++home) {
            studios.push_back(stage.Home(1, sim::ApartmentClass::Studio));
        }
        stage.Skip(3);
        stage.Robot({.home = studios.front(), .job = office, .credits = 5000});
        for (int lodger = 0; lodger != 10; ++lodger) {
            stage.Robot({.home = dorm, .job = office, .credits = 1});
        }
        sim::World world = stage.Build();
        const auto streak = static_cast<sim::Tick>(settings.construction.streakNights);
        world.RunFor(((streak + 1) * sim::kMinutesPerDay) + 60);
        const sim::City& city = world.State().city;
        const bool homes = std::ranges::any_of(world.State().projects, [&](const sim::Project& project) {
            const auto building = std::ranges::find(city.buildings, project.building, &sim::Building::id);
            return building != city.buildings.end() && building->kind == sim::BuildingKind::Habitat &&
                   !building->name.starts_with("Dormitory");
        });
        EXPECT_TRUE(homes) << "no hab block for the lodgers";
        // One habitat goes up at a time, though homes stay short.
        world.RunFor(sim::kMinutesPerDay);
        EXPECT_EQ(std::ranges::count_if(world.State().projects,
                                        [&](const sim::Project& project) {
                                            const auto building = std::ranges::find(world.State().city.buildings,
                                                                                    project.building, &sim::Building::id);
                                            return project.kind == sim::ProjectKind::Build &&
                                                   building->kind == sim::BuildingKind::Habitat;
                                        }),
                  1);
    });
}

// The growth of a town is in its chronicle (task K, step K19): a night that
// founds a second gang (robots outnumber robotsPerGang to one), a bank (robots outnumber robotsPerBank to one) and
// a corporation (jobs short, the one corporation of industry full) is told,
// each entry reading as a sentence that names what was founded.
TEST(StagedCity, ATownTellsItsGrowth) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        sim::SimSettings settings;
        settings.city.seedTown = 1;
        settings.economy.robotsPerBank = 4;
        settings.economy.workplacesPerCorporation = 1;
        settings.construction.streakNights = 1;
        settings.crime.robotsPerGang = 6;
        staged::Stage stage(seed, 0, settings);
        const sim::EntityId office = stage.Workspace(2);
        const sim::EntityId dorm = stage.Home(20, sim::ApartmentClass::Dorm);
        stage.Home(4, sim::ApartmentClass::Dorm);  // Turf for the new gang.
        stage.Gang("Old Gang", dorm);
        for (int robot = 0; robot != 12; ++robot) {
            // Two with jobs, the rest out of work: jobs are short.
            stage.Robot({.home = dorm, .job = robot < 2 ? office : sim::EntityId{},
                         .credits = 5000});
        }
        sim::World world = stage.Build();
        const staged::Recorder log(world);
        world.RunFor((2 * sim::kMinutesPerDay) + 60);
        for (const sim::EventKind kind : {sim::EventKind::BankFounded, sim::EventKind::CorporationFounded,
                                          sim::EventKind::GangFormed}) {
            EXPECT_GE(log.Count(kind), 1U) << "kind " << static_cast<int>(kind);
            const auto& chronicle = world.State().chronicle;
            const auto found = std::ranges::find(chronicle, kind, &sim::ChronicleEntry::kind);
            ASSERT_NE(found, chronicle.end()) << "kind " << static_cast<int>(kind);
            const sim::SimEvent event{.tick = found->tick, .kind = found->kind,
                                      .credits = found->credits, .account = found->account};
            const std::string told = world.Describe(event);
            EXPECT_EQ(told.find("unknown"), std::string::npos) << told;
            EXPECT_EQ(told.find("(none)"), std::string::npos) << told;
        }
        EXPECT_TRUE(sim::ValidateWorldState(world.State()).has_value());
    });
}

// A station's opening is told by the station's name (the chronicle keeps
// every StationOpened, Chronicle.cpp's IsNotable).
TEST(StagedCity, AStationOpeningIsToldByName) {
    staged::Stage stage;
    stage.Home();
    sim::WorldState state = stage.State();
    state.city.stations.push_back({.node = sim::NodeId{0}, .name = "Ash Gate"});
    auto staged = sim::World::Staged(std::move(state));
    ASSERT_TRUE(staged.has_value()) << staged.error();
    const sim::World& world = *staged;
    const std::string told = world.Describe({.tick = 60, .kind = sim::EventKind::StationOpened, .credits = 0});
    EXPECT_NE(told.find("Ash Gate"), std::string::npos) << told;
}

// Two demolitions the same night (found by the functional suite, seed 9 on
// day 39): the first erases its building, which shifts the buildings after
// it, and the second moves its tenant out. The tenant's walk must start down
// its own building's stairs, not those of the building that now stands
// where its building stood in the list - a one-floor home whose floor 2 does
// not exist.
// REQ-181
TEST(StagedCity, AMoveOutTheNightAnotherBuildingComesDownWalksFromItsOwnStairs) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        const sim::Tick start = sim::kMinutesPerDay - 10;
        staged::Stage stage(seed, start);
        const sim::EntityId first = stage.Home(1);  // Empty: it comes down tonight.
        const sim::EntityId lobby = stage.Home(1);
        const sim::EntityId flat = stage.AddRoom(
            lobby, {.name = "Top Flat", .kind = sim::RoomKind::Apartment, .floor = 2, .capacity = 2,
                    .rent = 40, .apartmentClass = sim::ApartmentClass::OneBedroom});
        stage.Home(1);  // One floor, next in the list after the tenant's.
        stage.Home(2);
        const sim::EntityId tenant =
            stage.Robot({.home = flat, .holdUntil = sim::kMinutesPerDay + 600, .credits = 0});
        sim::WorldState state = stage.Build().State();
        const auto utilities = std::ranges::find(state.economy.organizations, sim::Sector::Utilities,
                                                 &sim::Organization::sector);
        ASSERT_NE(utilities, state.economy.organizations.end());
        const auto buildingOf = [&](sim::EntityId room) {
            return std::ranges::find_if(state.city.buildings, [&](const sim::Building& b) {
                return std::ranges::any_of(b.rooms, [&](const sim::Room& r) { return r.id == room; });
            })->id;
        };
        state.projects.push_back({.building = buildingOf(first), .owner = utilities->id, .daysLeft = 1,
                                  .reason = sim::ProjectReason::Redevelopment,
                                  .kind = sim::ProjectKind::Demolish});
        state.projects.push_back({.building = buildingOf(lobby), .owner = utilities->id, .daysLeft = 1,
                                  .reason = sim::ProjectReason::Redevelopment,
                                  .kind = sim::ProjectKind::Demolish, .noticeLeft = 2});
        auto loaded = sim::World::FromState(std::move(state));
        ASSERT_TRUE(loaded.has_value()) << loaded.error();
        sim::World world = std::move(*loaded);
        world.RunFor(sim::kMinutesPerDay - start);
        const sim::Robot& moved = *world.FindRobot(tenant);
        ASSERT_EQ(moved.activity, sim::RobotActivity::Walking);
        const auto valid = sim::ValidateWorldState(world.State());
        EXPECT_TRUE(valid.has_value()) << (valid ? "" : valid.error());
    });
}

// Organizations build and own dorms; robots only rent them. A rich robot
// renting a dorm bed and one renting a studio, both keen to buy every night:
// the studio is bought, a dorm never. A robot
// that owns a dorm all the same (an inheritance, an older save) sells it to
// the housing trust at midnight, and the money adds up.
TEST(StagedCity, RobotsRentDormsButNeverOwnThem) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        sim::SimSettings settings;
        settings.economy.buyPercent = 100;
        staged::Stage stage(seed, sim::kMinutesPerDay - 60, settings);
        const sim::EntityId office = stage.Workspace(4);
        const sim::EntityId dorm = stage.Home(4, sim::ApartmentClass::Dorm);
        const sim::EntityId spareDorm = stage.Home(4, sim::ApartmentClass::Dorm);
        const sim::EntityId studio = stage.Home(1, sim::ApartmentClass::Studio);
        const sim::EntityId lodger = stage.Robot({.home = dorm, .job = office, .credits = 200000});
        stage.Robot({.home = studio, .job = office, .credits = 200000});
        sim::WorldState state = stage.Build().State();
        const auto ownerOf = [](const sim::WorldState& world, sim::EntityId room) {
            for (const sim::Building& building : world.city.buildings) {
                for (const sim::Room& each : building.rooms) {
                    if (each.id == room) {
                        return each.owner;
                    }
                }
            }
            return sim::EntityId{};
        };
        const sim::EntityId trust = ownerOf(state, studio);
        ASSERT_TRUE(std::ranges::none_of(state.robots, [&](const sim::Robot& robot) { return robot.id == trust; }))
            << "homes start the trust's";
        // The lodger's dorm is a dormitory the trust built, as construction
        // raises them; the spare dorm is the lodger's already, as an
        // inheritance leaves it.
        for (sim::Building& building : state.city.buildings) {
            for (sim::Room& room : building.rooms) {
                room.owner = room.id == dorm ? trust : room.id == spareDorm ? lodger : room.owner;
            }
        }
        auto loaded = sim::World::FromState(std::move(state));
        ASSERT_TRUE(loaded.has_value()) << loaded.error();
        sim::World world = std::move(*loaded);
        const staged::Recorder log(world);

        world.RunFor(61);  // Just past midnight.
        EXPECT_EQ(ownerOf(world.State(), spareDorm), trust) << "sold back at midnight";
        EXPECT_TRUE(std::ranges::any_of(log.Events(), [&](const sim::SimEvent& event) {
            return event.kind == sim::EventKind::SoldProperty && event.robot == lodger && event.room == spareDorm &&
                   event.credits > 0;
        })) << "paid for it";
        world.RunFor(3 * sim::kMinutesPerDay);
        // The scene lets robots buy: the studio is a robot's now.
        EXPECT_NE(world.FindRobot(ownerOf(world.State(), studio)), nullptr);
        for (const sim::Building& building : world.State().city.buildings) {
            for (const sim::Room& room : building.rooms) {
                if (room.apartmentClass == sim::ApartmentClass::Dorm) {
                    EXPECT_EQ(world.FindRobot(room.owner), nullptr) << room.name;
                }
            }
        }
        EXPECT_TRUE(sim::ValidateEconomy(world.State()).has_value());
    });
}
