// REQ-339: offices keep snacks, coolant and cups for their staff.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <utility>

#include "Staged.hpp"
#include "TradeRules.hpp"
#include "mechapunk/sim/World.hpp"

namespace {

namespace sim = mechapunk::sim;

constexpr sim::Good kSnack{sim::ItemKind::Snack};
constexpr sim::Good kCoolant{sim::ItemKind::Coolant};
constexpr sim::Good kCup{sim::ItemKind::Cup};

// An office with room for two and one robot at work there.
struct Scene {
    staged::Stage stage;
    sim::EntityId office;
    sim::EntityId robot;
};

Scene Staff(std::int32_t fun, std::int32_t condition) {
    Scene scene;
    const sim::EntityId home = scene.stage.Home();
    scene.office = scene.stage.Workspace(2);
    for (sim::Building& building : scene.stage.State().city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (room.id == scene.office) {
                room.name = "Office Floor 1-01";
            }
        }
    }
    scene.robot = scene.stage.Robot({.name = "Clerk", .home = home, .job = scene.office, .holdUntil = sim::kMinutesPerDay, .credits = 500,
                                     .needs = {.charge = 900, .condition = condition, .social = 900, .fun = fun}});
    return scene;
}

}  // namespace

TEST(OfficeSupplies, OnlyOfficesKeepThem) {
    const auto room = [](const char* name, sim::RoomKind kind) {
        sim::Room made;
        made.name = name;
        made.kind = kind;
        made.capacity = 10;
        return made;
    };
    const sim::ItemSettings settings;
    for (const char* name : {"Office Floor 3-01", "Works Office 2"}) {
        const auto targets = sim::TargetsOf(settings, room(name, sim::RoomKind::Workspace));
        ASSERT_EQ(targets.size(), 3U) << name;
        for (const sim::GoodTarget& each : targets) {
            EXPECT_GT(each.count, 0);
            EXPECT_EQ(each.least, 0) << "never at any cost";
        }
    }
    EXPECT_FALSE(sim::IsOffice(room("Production Line 1", sim::RoomKind::Workspace)));
    EXPECT_FALSE(sim::IsOffice(room("Kitchen 1-01", sim::RoomKind::Workspace)));
    EXPECT_FALSE(sim::IsOffice(room("Office Floor 1-01", sim::RoomKind::VacantStore)));
}

TEST(OfficeSupplies, TheStaffUsesThemWhenItsShiftEnds) {
    Scene scene = Staff(100, 500);
    sim::World world = scene.stage.Build();
    sim::TradeRules trade(world);
    const sim::ItemSettings& items = world.State().settings.items;
    ASSERT_EQ(trade.Count(scene.office, kSnack), items.homeSnacks * 2);
    sim::Robot robot = *world.FindRobot(scene.robot);
    trade.EndShift(robot);
    EXPECT_EQ(trade.Count(scene.office, kSnack), items.homeSnacks * 2 - 1);
    EXPECT_EQ(trade.Count(scene.office, kCoolant), items.homeCoolant * 2 - 1);
    EXPECT_EQ(robot.needs.fun, 100 + items.snackFun);
    EXPECT_EQ(robot.needs.condition, 500 + items.coolantCondition);
    // Until nothing is left.
    for (int shift = 0; shift < 20; ++shift) {
        robot.needs.fun = 100;
        robot.needs.condition = 500;
        trade.EndShift(robot);
    }
    EXPECT_EQ(trade.Count(scene.office, kSnack), 0);
    EXPECT_EQ(robot.needs.fun, 100);
}

TEST(OfficeSupplies, WhoNeedsNothingTakesNothing) {
    Scene scene = Staff(900, 900);
    sim::World world = scene.stage.Build();
    sim::TradeRules trade(world);
    const std::int64_t before = trade.Count(scene.office, kSnack) + trade.Count(scene.office, kCoolant);
    sim::Robot robot = *world.FindRobot(scene.robot);
    trade.EndShift(robot);
    EXPECT_EQ(trade.Count(scene.office, kSnack) + trade.Count(scene.office, kCoolant), before);
}

TEST(OfficeSupplies, AreBoughtInTheCityWithMoneyToSpare) {
    const sim::World world = sim::World::Generate({.seed = 1, .robots = 3000});
    // What the offices order with `made` snacks at each maker, each company
    // having `credits`.
    const auto ordered = [&](std::uint32_t made, std::int64_t credits) {
        sim::WorldState state = world.State();
        state.trade.deliveries.clear();
        std::erase_if(state.items, [](const sim::Item& item) { return item.place == sim::ItemPlace::Room && item.kind == sim::ItemKind::Snack; });
        for (sim::Organization& each : state.economy.organizations) {
            state.economy.created += credits - each.credits;
            each.credits = credits;
        }
        for (const sim::Building& building : state.city.buildings) {
            for (const sim::Room& room : building.rooms) {
                if (made > 0 && sim::MakesGoods(room)) {
                    state.items.push_back({.id = state.itemIds.Allocate(), .kind = sim::ItemKind::Snack,
                                           .material = sim::RulesOf(sim::ItemKind::Snack).materials[0], .count = made,
                                           .owner = room.owner, .place = sim::ItemPlace::Room, .where = room.id});
                }
            }
        }
        auto loaded = sim::World::FromState(std::move(state));
        if (!loaded) {
            throw std::logic_error(loaded.error());
        }
        sim::TradeRules(*loaded).Order(true);
        std::int64_t count = 0;
        for (const sim::Delivery& each : loaded->State().trade.deliveries) {
            count += each.kind == sim::ItemKind::Snack && sim::IsOffice(*loaded->Rooms().Find(each.to)->room) ? each.count : 0;
        }
        return count;
    };
    EXPECT_GT(ordered(20000, 1000000), 0);
    EXPECT_EQ(ordered(20000, 0), 0) << "not its own goods either: the courier costs";
    EXPECT_EQ(ordered(0, 1000000), 0) << "nothing from abroad";
}

// What a closed room leaves does not pile up in an office.
TEST(OfficeSupplies, NoOfficeIsAStoreForLeftovers) {
    Scene scene = Staff(900, 900);
    const sim::EntityId closed = scene.stage.Venue(sim::RoomKind::VacantStore);
    sim::World world = scene.stage.Build();
    sim::TradeRules trade(world);
    const std::int64_t before = trade.Count(scene.office, kSnack);
    trade.Put({.kind = sim::ItemKind::Snack, .material = sim::RulesOf(sim::ItemKind::Snack).materials[0], .count = 200,
               .owner = world.Rooms().Find(scene.office)->room->owner, .place = sim::ItemPlace::Room, .where = closed});
    trade.StartBooks();
    trade.Night();
    EXPECT_EQ(trade.Count(closed, kSnack), 0);
    EXPECT_EQ(trade.Count(scene.office, kSnack), before);
}
