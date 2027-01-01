// Goods in use: guests, shopping, homes, tools and body parts (REQ-322).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <string>

#include "Staged.hpp"
#include "TradeRules.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/Wardrobe.hpp"
#include "mechapunk/sim/World.hpp"

namespace {

namespace sim = mechapunk::sim;

const sim::Room& RoomOf(const sim::World& world, sim::EntityId id) { return *world.Rooms().Find(id)->room; }

// A robot that stands at `home` and is about to go to nowhere by itself.
staged::RobotSpec Resident(sim::EntityId home, sim::EntityId job = {}) {
    return {.name = "Tester", .home = home, .job = job, .holdUntil = sim::kMinutesPerDay, .credits = 5000,
            .needs = {.charge = 900, .condition = 500, .social = 900, .fun = 100}};
}

TEST(TradeUse, ADinerServesUntilItsMealsAreGone) {
    staged::Stage stage;
    const sim::EntityId diner = stage.Venue(sim::RoomKind::Diner, 1);
    sim::World world = stage.Build();
    sim::TradeRules trade(world);
    const sim::Room& room = RoomOf(world, diner);
    for (std::int64_t meal = 0; meal != world.State().settings.items.mealsPerSeat; ++meal) {
        EXPECT_TRUE(trade.CanServe(room));
        EXPECT_TRUE(trade.Serve(room));
    }
    EXPECT_FALSE(trade.CanServe(room));
    EXPECT_FALSE(trade.Serve(room));
    EXPECT_EQ(world.State().trade.today.guestsServed, world.State().settings.items.mealsPerSeat);
    EXPECT_EQ(world.State().trade.today.guestsUnserved, 1);
    EXPECT_EQ(world.State().trade.today.Of(sim::ItemKind::Meal).used, world.State().settings.items.mealsPerSeat);
}

TEST(TradeUse, ABottlePoursItsDrinks) {
    staged::Stage stage;
    const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar, 1);
    sim::World world = stage.Build();
    sim::TradeRules trade(world);
    const sim::ItemSettings& items = world.State().settings.items;
    for (std::int64_t drink = 0; drink != items.bottlesPerSeat * items.drinksPerBottle; ++drink) {
        ASSERT_TRUE(trade.Serve(RoomOf(world, bar))) << drink;
    }
    EXPECT_FALSE(trade.Serve(RoomOf(world, bar)));
    EXPECT_EQ(world.State().trade.today.Of(sim::ItemKind::Bottle).used, items.bottlesPerSeat);
}

// FR-003: a guest who is not served pays nothing and gains less.
TEST(TradeUse, AnUnservedGuestPaysNothing) {
    for (const bool stocked : {true, false}) {
        staged::Stage stage(1, 12 * sim::kMinutesPerHour);
        const sim::EntityId home = stage.Home();
        const sim::EntityId diner = stage.Venue(sim::RoomKind::Diner, 10);
        if (!stocked) {
            stage.State().settings.items.mealsPerSeat = 0;
        }
        staged::RobotSpec spec = Resident(home);
        spec.holdUntil = 0;
        const sim::EntityId robot = stage.Robot(spec);
        stage.RobotOf(robot).activity = sim::RobotActivity::Walking;
        stage.RobotOf(robot).destination = diner;
        stage.RobotOf(robot).departedAt = stage.Start();
        stage.RobotOf(robot).nextActionAt = stage.Start() + 1;
        const sim::NodeId corner = stage.State().city.nodes.front().id;
        stage.RobotOf(robot).route = {sim::RouteStep{.kind = sim::StepKind::Street,
                                                     .starts = static_cast<double>(stage.Start()),
                                                     .ends = static_cast<double>(stage.Start() + 1),
                                                     .fromNode = corner,
                                                     .toNode = corner}};
        sim::World world = stage.Build();
        std::int64_t paid = -1;
        world.SetEventSink([&](const sim::SimEvent& event) {
            if (event.kind == sim::EventKind::ArrivedAtVenue && paid < 0) {
                paid = event.credits;
            }
        });
        world.RunFor(3);
        ASSERT_GE(paid, 0) << "the robot reached the diner";
        EXPECT_EQ(paid > 0, stocked);
        EXPECT_EQ(world.FindRobot(robot)->unserved, !stocked);
    }
}

TEST(TradeUse, ARobotShopsForItsHomeAndUsesWhatItBought) {
    staged::Stage stage;
    const sim::EntityId home = stage.Home(1, sim::ApartmentClass::Studio, 10);
    const sim::EntityId shop = stage.Venue(sim::RoomKind::Shop);
    const sim::EntityId id = stage.Robot(Resident(home));
    sim::World world = stage.Build();
    sim::TradeRules trade(world);
    sim::Robot robot = *world.FindRobot(id);
    EXPECT_EQ(trade.HomeWant(robot), 100) << "a stage's home is empty";
    const std::int64_t shelf = trade.Count(shop, {sim::ItemKind::Snack});
    const sim::TradeRules::Basket basket = trade.FillBag(robot, RoomOf(world, shop));
    EXPECT_TRUE(basket.served);
    EXPECT_GT(basket.price, 0);
    EXPECT_EQ(robot.held, std::vector{sim::HeldItem::Shopping});
    const sim::ItemSettings& items = world.State().settings.items;
    EXPECT_EQ(trade.Count(shop, {sim::ItemKind::Snack}), shelf - items.homeSnacks);
    EXPECT_EQ(trade.Count(id, {sim::ItemKind::Snack}), items.homeSnacks);

    // With the bag in hand it wants nothing more.
    EXPECT_EQ(trade.HomeWant(robot), 0);
    EXPECT_EQ(trade.FillBag(robot, RoomOf(world, shop)).price, 0);

    trade.ComeHome(robot);
    EXPECT_EQ(trade.Count(id, {sim::ItemKind::Snack}), 0);
    // One snack was eaten off a plate and one coolant used at once.
    EXPECT_EQ(trade.Count(home, {sim::ItemKind::Snack}), items.homeSnacks - 1);
    EXPECT_EQ(trade.Count(home, {sim::ItemKind::Coolant}), items.homeCoolant - 1);
    EXPECT_EQ(robot.needs.fun, 100 + items.snackFun);
    EXPECT_EQ(robot.needs.condition, 500 + items.coolantCondition);
    EXPECT_LT(trade.HomeWant(robot), 100);
}

TEST(TradeUse, NobodyBuysWithoutMoneyOrAFreeHand) {
    staged::Stage stage;
    const sim::EntityId home = stage.Home();
    const sim::EntityId shop = stage.Venue(sim::RoomKind::Shop);
    const sim::EntityId id = stage.Robot(Resident(home));
    sim::World world = stage.Build();
    sim::TradeRules trade(world);
    sim::Robot poor = *world.FindRobot(id);
    poor.credits = 0;
    EXPECT_EQ(trade.FillBag(poor, RoomOf(world, shop)).price, 0);
    EXPECT_TRUE(poor.held.empty());
    sim::Robot busy = *world.FindRobot(id);
    busy.held = {sim::HeldItem::Tool, sim::HeldItem::Parcel};
    EXPECT_EQ(trade.FillBag(busy, RoomOf(world, shop)).price, 0);
    EXPECT_EQ(world.State().trade.today.shoppers, 0);
}

TEST(TradeUse, AShiftWearsTheWorkplacesTool) {
    staged::Stage stage;
    const sim::EntityId home = stage.Home();
    const sim::EntityId station = stage.PoliceStation(1);
    const sim::EntityId id = stage.Robot(Resident(home, station));
    sim::World world = stage.Build();
    sim::TradeRules trade(world);
    ASSERT_EQ(trade.Count(station, {sim::ItemKind::Baton}), 1);
    const std::int32_t wear = sim::WearOf(world.ItemsAt(station).front());
    ASSERT_GT(wear, 0);
    sim::Robot robot = *world.FindRobot(id);
    for (int shift = 0; shift != (999 + wear) / wear; ++shift) {
        EXPECT_EQ(trade.Count(station, {sim::ItemKind::Baton}), 1);
        trade.EndShift(robot);
    }
    EXPECT_EQ(trade.Count(station, {sim::ItemKind::Baton}), 0);
    EXPECT_EQ(world.State().trade.today.Of(sim::ItemKind::Baton).broken, 1);
}

// What a robot wears of one slot.
std::string Worn(sim::World& world, sim::EntityId robot, sim::WardrobeSlot slot) {
    std::string name;
    int count = 0;
    for (const sim::Item& item : world.ItemsAt(robot)) {
        const auto design = std::ranges::find(sim::Designs(), item.design, &sim::Design::name);
        if (item.place == sim::ItemPlace::Worn && design->slot == slot) {
            name = item.design;
            ++count;
        }
    }
    EXPECT_EQ(count, 1);
    return name;
}

// FR-023: the hand comes off the clinic's shelf, in the robot's own style.
TEST(TradeUse, AClinicFitsAHandItHas) {
    staged::Stage stage;
    const sim::EntityId home = stage.Home();
    const sim::EntityId clinic = stage.Venue(sim::RoomKind::Clinic);
    const sim::EntityId id = stage.Robot(Resident(home));
    sim::World world = stage.Build();
    sim::TradeRules trade(world);
    const std::string hand = Worn(world, id, sim::WardrobeSlot::LeftHand);
    const sim::Robot& robot = *world.FindRobot(id);
    ASSERT_TRUE(trade.HasPart(RoomOf(world, clinic), robot, sim::BodyPart::LeftHand));
    EXPECT_EQ(trade.FitPart(RoomOf(world, clinic), robot, sim::BodyPart::LeftHand), sim::kWholePart);
    EXPECT_EQ(Worn(world, id, sim::WardrobeSlot::LeftHand), hand);
    EXPECT_FALSE(trade.HasPart(RoomOf(world, clinic), robot, sim::BodyPart::LeftHand));
    EXPECT_FALSE(trade.FitPart(RoomOf(world, clinic), robot, sim::BodyPart::LeftHand));
    EXPECT_TRUE(trade.HasPart(RoomOf(world, clinic), robot, sim::BodyPart::RightHand));
    EXPECT_TRUE(sim::ValidateWorldState(world.State()));
    // The clinic orders another.
    trade.Order(true);
    EXPECT_TRUE(trade.HasPart(RoomOf(world, clinic), robot, sim::BodyPart::LeftHand));
}

TEST(TradeUse, AScrappedRobotsLimbsGoToTheBlackMarket) {
    staged::Stage stage;
    const sim::EntityId home = stage.Home();
    const sim::EntityId market = stage.Venue(sim::RoomKind::BlackMarket);
    const sim::EntityId id = stage.Robot(Resident(home));
    sim::World world = stage.Build();
    sim::TradeRules trade(world);
    sim::Robot robot = *world.FindRobot(id);
    EXPECT_FALSE(trade.HasPart(RoomOf(world, market), robot, sim::BodyPart::Legs));
    const std::string legs = Worn(world, id, sim::WardrobeSlot::Legs);
    sim::Part(robot.body, sim::BodyPart::LeftHand).lost = true;
    sim::Part(robot.body, sim::BodyPart::LeftHand).condition = 0;
    sim::Part(robot.body, sim::BodyPart::Legs).condition = 300;
    trade.Salvage(robot);
    const std::vector<sim::Item> parts = world.ItemsAt(market);
    ASSERT_EQ(parts.size(), 2U) << "the right hand and the legs";
    const auto sold = std::ranges::find(parts, legs, &sim::Item::design);
    ASSERT_NE(sold, parts.end());
    EXPECT_EQ(sold->condition, 300);
    EXPECT_TRUE(world.ItemsAt(id).empty());
}

}  // namespace
