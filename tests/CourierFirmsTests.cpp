// Courier companies and their depots (REQ-325).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>

#include "Staged.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace {

namespace sim = mechapunk::sim;

TEST(CourierFirms, DepotsAndPlacesFollowTheRobots) {
    const sim::DeliverySettings settings;
    EXPECT_EQ(sim::DepotsFor(settings, 1), 1);
    EXPECT_EQ(sim::DepotsFor(settings, 2500), 1);
    EXPECT_EQ(sim::DepotsFor(settings, 10000), 4);
    EXPECT_EQ(sim::PlacesOfDepot(settings, 30, 1), 2U);
    EXPECT_EQ(sim::PlacesOfDepot(settings, 1600, 1), 10U);
    EXPECT_EQ(sim::PlacesOfDepot(settings, 10000, 4), 16U);
}

// FR-025, FR-026: a city and a town start with a depot, owned by a company of
// its own kind with owners, and with couriers.
TEST(CourierFirms, ACityStartsWithCouriers) {
    for (const bool town : {false, true}) {
        const sim::World world = sim::World::Generate(
            {.seed = 3, .robots = town ? 30U : 600U, .settings = town ? sim::TownSettings() : sim::SimSettings{}});
        const std::vector<sim::RoomRef>& depots = world.Rooms().RoomsOfKind(sim::RoomKind::CourierDepot);
        ASSERT_EQ(depots.size(), 1U) << town;
        const sim::Organization* firm = world.FindOrganization(depots.front().room->owner);
        ASSERT_NE(firm, nullptr);
        EXPECT_EQ(firm->sector, sim::Sector::Delivery);
        EXPECT_TRUE(sim::IsBusiness(*firm));
        EXPECT_FALSE(firm->owners.empty());
        EXPECT_GT(firm->credits, 0);
        const auto couriers = std::ranges::count(world.State().robots, depots.front().room->id, &sim::Robot::workspace);
        EXPECT_EQ(couriers, static_cast<std::ptrdiff_t>(sim::JobsAt(*depots.front().room))) << town;
        EXPECT_TRUE(sim::ValidateWorldState(world.State()));
    }
}

// The stage of a night: a depot, an empty unit and a rich robot at home.
struct Scene {
    staged::Stage stage{1, sim::kMinutesPerDay - 1};
    sim::EntityId depot = stage.Venue(sim::RoomKind::CourierDepot, 2);
    sim::EntityId unit = stage.Venue(sim::RoomKind::VacantStore, 2);
    // Else City Hall would take the empty unit for one.
    sim::EntityId police = stage.PoliceStation();
    sim::EntityId home = stage.Home();
    sim::EntityId rich = stage.Robot({.name = "Rich", .home = home, .holdUntil = 3 * sim::kMinutesPerDay, .credits = 50000});

    Scene() { stage.State().settings.venues.openUnitPercent = 100; }
};

// FR-026: too much late two nights running opens another one, founded by a
// robot, and that is that.
TEST(CourierFirms, LateDeliveriesOpenAnotherDepot) {
    for (const std::int64_t nights : {1, 2}) {
        Scene scene;
        scene.stage.State().trade.lateNights = nights;
        sim::World world = scene.stage.Build();
        world.Step();
        const std::vector<sim::RoomRef>& depots = world.Rooms().RoomsOfKind(sim::RoomKind::CourierDepot);
        ASSERT_EQ(depots.size(), nights == 2 ? 2U : 1U);
        if (nights == 2) {
            const sim::Organization* firm = world.FindOrganization(world.Rooms().Find(scene.unit)->room->owner);
            ASSERT_NE(firm, nullptr);
            EXPECT_EQ(firm->sector, sim::Sector::Delivery);
            EXPECT_TRUE(std::ranges::contains(firm->owners, scene.rich, &sim::Share::owner));
            EXPECT_EQ(world.State().trade.lateNights, 0);
        }
        EXPECT_TRUE(sim::ValidateWorldState(world.State()));
    }
}

// A city that has outgrown its depot gets the next one when its couriers have
// their hands full or bring things late, not for its robots alone.
// REQ-330
TEST(CourierFirms, ABiggerCityGetsADepotForItsWork) {
    struct Case {
        std::uint32_t visits;
        std::int64_t lateNights;
        std::size_t depots;
    };
    for (const Case& each : {Case{.visits = 0, .lateNights = 0, .depots = 1}, Case{.visits = 100, .lateNights = 0, .depots = 2},
                             Case{.visits = 3, .lateNights = 2, .depots = 2}}) {
        Scene scene;
        scene.stage.State().settings.delivery.robotsPerDepot = 1;
        scene.stage.Robot({.name = "Second", .home = scene.home, .holdUntil = 3 * sim::kMinutesPerDay});
        scene.stage.State().trade.lateNights = each.lateNights;
        sim::WorldState state = scene.stage.Build().State();
        for (sim::Building& building : state.city.buildings) {
            for (sim::Room& room : building.rooms) {
                room.visits = room.id == scene.depot ? each.visits : room.visits;
            }
        }
        auto world = sim::World::FromState(std::move(state));
        ASSERT_TRUE(world) << world.error();
        world->Step();
        EXPECT_EQ(world->Rooms().RoomsOfKind(sim::RoomKind::CourierDepot).size(), each.depots) << each.visits << " " << each.lateNights;
    }
}

// Nobody could open one tonight: it is still wanted tomorrow.
TEST(CourierFirms, ADepotIsAskedForUntilOneOpens) {
    Scene scene;
    const sim::EntityId from = scene.stage.Venue(sim::RoomKind::Diner, 5);
    const sim::EntityId to = scene.stage.Venue(sim::RoomKind::Diner, 5);
    scene.stage.State().settings.venues.openUnitPercent = 0;
    scene.stage.State().settings.delivery.lateHours = 1;
    sim::WorldState state = scene.stage.Build().State();
    state.trade.lateNights = 2;
    const auto ownerOf = [&](sim::EntityId room) { return sim::RoomIndex(state.city).Find(room)->room->owner; };
    state.trade.deliveries.push_back({.id = sim::EntityId{state.trade.nextDelivery++}, .kind = sim::ItemKind::Meal, .count = 1, .from = from,
                                      .to = to, .seller = ownerOf(from), .buyer = ownerOf(to), .price = 5});
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world) << world.error();
    world->Step();
    EXPECT_EQ(world->Rooms().RoomsOfKind(sim::RoomKind::CourierDepot).size(), 1U);
    EXPECT_EQ(world->State().trade.lateNights, 3);
}

// A depot nobody needs closes after some nights and its company with it, but
// never the last one.
TEST(CourierFirms, AQuietDepotClosesButNotTheLast) {
    Scene scene;
    const sim::EntityId second = scene.stage.Venue(sim::RoomKind::CourierDepot, 2);
    scene.stage.State().settings.venues.openUnitPercent = 0;
    sim::World world = scene.stage.Build();
    const sim::EntityId firm = world.Rooms().Find(scene.depot)->room->owner;
    ASSERT_NE(firm, world.Rooms().Find(second)->room->owner);
    const auto nights = static_cast<sim::Tick>(world.State().settings.venues.closeAfterNights);
    world.RunFor(1 + ((nights + 3) * sim::kMinutesPerDay));
    EXPECT_EQ(world.Rooms().RoomsOfKind(sim::RoomKind::CourierDepot).size(), 1U);
    EXPECT_FALSE(sim::IsOpen(*world.FindOrganization(firm)));
    EXPECT_TRUE(sim::ValidateWorldState(world.State()));
}

// What a delivery costs follows the couriers' costs, within bounds.
TEST(CourierFirms, TheFeeFollowsTheCosts) {
    Scene scene;
    // One courier, paid and with nothing to carry.
    scene.stage.Robot({.name = "Runner", .home = scene.home, .job = scene.depot});
    sim::World world = scene.stage.Build();
    const std::int64_t usual = world.State().settings.delivery.fee;
    ASSERT_EQ(world.State().trade.courierFee, usual);
    world.RunFor(1 + (4 * sim::kMinutesPerDay));
    EXPECT_GT(world.State().trade.courierFee, usual);
    EXPECT_LE(world.State().trade.courierFee, usual * 4);
}

}  // namespace
