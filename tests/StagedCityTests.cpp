// City-level rules on staged scenes (task Z, step Z6): what construction
// raises and when. Every test runs on seeds 1 to 10.

#include <gtest/gtest.h>

#include <algorithm>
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
