// Customs in City Hall: goods from abroad for robots and companies (REQ-323).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "Staged.hpp"
#include "TradeRules.hpp"
#include "mechapunk/sim/Intercity.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace {

namespace sim = mechapunk::sim;

constexpr std::size_t Of(sim::ItemKind kind) { return static_cast<std::size_t>(kind); }

const sim::Room& CustomsOf(const sim::WorldState& state) {
    const sim::Building& hall = *state.city.FindBuilding(state.city.centre->cityHall);
    return *std::ranges::find(hall.rooms, sim::RoomKind::Customs, &sim::Room::kind);
}

const sim::Organization& Hall(const sim::WorldState& state) {
    return *std::ranges::find(state.economy.organizations, sim::OrganizationKind::Government, &sim::Organization::kind);
}

const sim::Room* RoomOf(const sim::WorldState& state, sim::RoomKind kind) {
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (room.kind == kind) {
                return &room;
            }
        }
    }
    return nullptr;
}

sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    if (!world) {
        throw std::runtime_error(world.error());
    }
    return std::move(*world);
}

// A small town on its first morning, with a clerk at the counter: a seed town
// has customs and a diner, and no shop.
sim::WorldState Morning() {
    sim::World town = sim::World::Generate({.seed = 6, .robots = 30, .settings = sim::TownSettings()});
    for (int minute = 0; minute != 7 * static_cast<int>(sim::kMinutesPerDay); ++minute) {
        town.Step();
        const sim::Room& customs = CustomsOf(town.State());
        if (sim::MinuteOfDay(town.CurrentTick()) > 9 * sim::kMinutesPerHour &&
            sim::MinuteOfDay(town.CurrentTick()) < 10 * sim::kMinutesPerHour &&
            std::ranges::any_of(town.State().robots, [&](const sim::Robot& robot) {
                return robot.location == customs.id && robot.activity == sim::RobotActivity::Working;
            })) {
            return town.State();
        }
    }
    throw std::runtime_error("no clerk came to customs in a week");
}

// Someone who is at home and has a pocket for shopping.
sim::Robot& Shopper(sim::WorldState& state) {
    sim::Robot& robot = *std::ranges::find_if(state.robots, [](const sim::Robot& each) {
        return each.activity == sim::RobotActivity::Resting && each.held.empty();
    });
    robot.savings = 0;
    robot.spentToday = 0;
    return robot;
}

// Gives a robot money without unbalancing the city's.
void Give(sim::WorldState& state, sim::Robot& robot, std::int64_t credits) {
    state.economy.created += credits - robot.credits;
    robot.credits = credits;
}

TEST(TradeCustoms, CityHallHasOneCustomsStaffedByTheFirstClerks) {
    const sim::WorldState state = Morning();
    const sim::Room& customs = CustomsOf(state);
    EXPECT_EQ(customs.floor, 0U);
    EXPECT_GT(std::ranges::count(state.robots, customs.id, &sim::Robot::workspace), 0);
    EXPECT_FALSE(sim::IsVenue(sim::RoomKind::Customs));
    EXPECT_TRUE(sim::CanVisit(sim::RoomKind::Customs));
    sim::WorldState without = state;
    for (sim::Building& building : without.city.buildings) {
        for (sim::Room& room : building.rooms) {
            room.kind = room.kind == sim::RoomKind::Customs ? sim::RoomKind::CivicOffice : room.kind;
        }
    }
    EXPECT_FALSE(sim::ValidateWorldState(without));
}

TEST(TradeCustoms, TheFeeIsRoundedUpAndTheLargestPriceIsWithinTheMoney) {
    EXPECT_EQ(sim::FeeOn(100, 20), 20);
    EXPECT_EQ(sim::FeeOn(1, 20), 1);
    EXPECT_EQ(sim::FeeOn(7, 0), 0);
    for (const std::int64_t percent : {0, 7, 20, 500}) {
        for (std::int64_t money = 0; money != 300; ++money) {
            const std::int64_t price = sim::PriceWithin(money, percent);
            EXPECT_LE(price + sim::FeeOn(price, percent), money);
            EXPECT_GT(price + 1 + sim::FeeOn(price + 1, percent), money);
        }
    }
    EXPECT_EQ(sim::PriceWithin(-5, 20), 0);
}

// FR-005, FR-006: the price leaves the city, the fee is City Hall's.
TEST(TradeCustoms, ARobotPaysPriceAndFeeAndCarriesItsGoods) {
    sim::WorldState state = Morning();
    sim::Robot& shopper = Shopper(state);
    const sim::EntityId id = shopper.id;
    Give(state, shopper, 5000);
    sim::World world = Load(std::move(state));
    sim::TradeRules trade(world);
    sim::Robot& robot = const_cast<sim::Robot&>(*world.FindRobot(id));
    ASSERT_GT(trade.CustomsWant(robot), 0) << "its home lacks things, and there is no shop";
    const sim::Economy before = world.State().economy;
    const std::int64_t hall = Hall(world.State()).credits;
    const std::int64_t revenue = Hall(world.State()).today.revenue;
    const std::int64_t pocket = robot.credits;
    const sim::StockCounts shelf = world.State().trade.customs;
    const std::int64_t feesBefore = world.State().trade.today.customsFees;
    const sim::TradeRules::Basket basket = trade.BuyAbroad(robot, CustomsOf(world.State()));
    ASSERT_TRUE(basket.served);
    std::int64_t price = 0;
    for (std::size_t kind = 0; kind != sim::kItemKindCount; ++kind) {
        price += (shelf.at(kind) - world.State().trade.customs.at(kind)) * sim::RulesOf(static_cast<sim::ItemKind>(kind)).basePrice;
    }
    ASSERT_GT(price, 0);
    const std::int64_t fee = sim::FeeOn(price, world.State().settings.customs.feePercent);
    EXPECT_EQ(basket.price, price + fee);
    EXPECT_EQ(robot.credits, pocket - price - fee);
    EXPECT_EQ(Hall(world.State()).credits, hall + fee);
    EXPECT_EQ(Hall(world.State()).today.revenue, revenue + fee);
    EXPECT_EQ(world.State().economy.destroyed, before.destroyed + price);
    EXPECT_EQ(world.State().economy.emissions.back().reason, sim::EmissionReason::Import);
    EXPECT_EQ(world.State().trade.today.customsFees, feesBefore + fee);
    EXPECT_EQ(robot.held, std::vector{sim::HeldItem::Shopping});
    EXPECT_GT(trade.Count(id, {sim::ItemKind::Snack}) + trade.Count(id, {sim::ItemKind::Coolant}), 0);
    EXPECT_TRUE(sim::ValidateWorldState(world.State()));
}

// FR-008: only with money it has, and it owes nothing.
TEST(TradeCustoms, WhoeverHasNoMoneyBuysNothing) {
    sim::WorldState state = Morning();
    sim::Robot& shopper = Shopper(state);
    const sim::EntityId id = shopper.id;
    Give(state, shopper, 0);
    sim::World world = Load(std::move(state));
    sim::TradeRules trade(world);
    sim::Robot& robot = const_cast<sim::Robot&>(*world.FindRobot(id));
    const std::size_t loans = world.State().economy.loans.size();
    EXPECT_EQ(trade.CustomsWant(robot), 0);
    const sim::TradeRules::Basket basket = trade.BuyAbroad(robot, CustomsOf(world.State()));
    EXPECT_FALSE(basket.served);
    EXPECT_EQ(basket.price, 0);
    EXPECT_EQ(robot.credits, 0);
    EXPECT_TRUE(robot.held.empty());
    EXPECT_EQ(world.State().economy.loans.size(), loans);
}

TEST(TradeCustoms, WithNoClerkAtTheCounterNothingIsSold) {
    sim::WorldState state = Morning();
    sim::Robot& shopper = Shopper(state);
    const sim::EntityId id = shopper.id;
    Give(state, shopper, 5000);
    for (sim::Robot& robot : state.robots) {
        if (robot.workspace == CustomsOf(state).id && robot.location == robot.workspace) {
            robot.workspace = {};
            robot.location = robot.apartment;
            robot.activity = sim::RobotActivity::Resting;
        }
    }
    sim::World world = Load(std::move(state));
    sim::TradeRules trade(world);
    sim::Robot& robot = const_cast<sim::Robot&>(*world.FindRobot(id));
    EXPECT_EQ(trade.CustomsWant(robot), 0) << "it does not even set out";
    EXPECT_FALSE(trade.BuyAbroad(robot, CustomsOf(world.State())).served);
    EXPECT_EQ(robot.credits, 5000);
}

// FR-008: what a shop has is not bought abroad.
TEST(TradeCustoms, AShopComesFirst) {
    for (const bool stocked : {true, false}) {
        sim::WorldState state = Morning();
        sim::Robot& shopper = Shopper(state);
        const sim::EntityId id = shopper.id;
        Give(state, shopper, 5000);
        // The diner becomes a shop.
        const sim::EntityId unit = RoomOf(state, sim::RoomKind::Diner)->id;
        for (sim::Building& building : state.city.buildings) {
            for (sim::Room& room : building.rooms) {
                room.kind = room.id == unit ? sim::RoomKind::Shop : room.kind;
            }
        }
        // It has fewer shifts than a diner: its cooks are let go.
        for (sim::Robot& robot : state.robots) {
            if (robot.workspace == unit && robot.activity != sim::RobotActivity::Working) {
                robot.workspace = {};
            }
        }
        sim::World world = Load(std::move(state));
        sim::TradeRules trade(world);
        if (stocked) {
            for (const sim::ItemKind kind : {sim::ItemKind::Plate, sim::ItemKind::Cup, sim::ItemKind::Snack,
                                             sim::ItemKind::Coolant, sim::ItemKind::Battery}) {
                trade.Put({.kind = kind, .count = 1, .place = sim::ItemPlace::Room, .where = unit});
            }
        }
        sim::Robot& robot = const_cast<sim::Robot&>(*world.FindRobot(id));
        EXPECT_EQ(trade.CustomsWant(robot) == 0, stocked);
        EXPECT_EQ(trade.BuyAbroad(robot, CustomsOf(world.State())).price == 0, stocked);
    }
}

// FR-007: a train fills the shelf, up to what a day's trains bring.
TEST(TradeCustoms, ATrainFillsTheShelf) {
    sim::WorldState state = Morning();
    const std::uint32_t train = sim::IntercityArrivals(state.settings.intercity).at(1);
    ASSERT_GT(train, sim::MinuteOfDay(state.tick));
    state.trade.customs = {};
    sim::World world = Load(std::move(state));
    const std::int64_t units = world.State().settings.customs.unitsPerTrain;
    world.RunFor(train - 1 - sim::MinuteOfDay(world.CurrentTick()));
    EXPECT_EQ(world.State().trade.customs.at(Of(sim::ItemKind::Wrench)), 0);
    world.Step();
    // Nobody in a seed town buys a wrench or a hand in this minute.
    EXPECT_EQ(world.State().trade.customs.at(Of(sim::ItemKind::Wrench)), units);
    EXPECT_EQ(world.State().trade.customs.at(Of(sim::ItemKind::BodyPart)), units / 10);
    world.RunFor(3 * sim::kMinutesPerDay);
    EXPECT_LE(world.State().trade.customs.at(Of(sim::ItemKind::Wrench)), sim::ShelfOf(world.State().settings, sim::ItemKind::Wrench));
}

// FR-009.
TEST(TradeCustoms, NoWeaponsButBatons) {
    const sim::SimSettings settings;
    for (const sim::ItemKind kind : {sim::ItemKind::Knife, sim::ItemKind::Pipe, sim::ItemKind::Pistol}) {
        EXPECT_EQ(sim::ShelfOf(settings, kind), 0) << sim::ItemKindName(kind);
    }
    EXPECT_GT(sim::ShelfOf(settings, sim::ItemKind::Baton), 0);
    const sim::WorldState state = Morning();
    EXPECT_EQ(state.trade.customs.at(Of(sim::ItemKind::Pistol)), 0);
}

// FR-019: goods a company bought come off what it pays for supplies, and what
// it sold is set aside before wages can take it.
TEST(TradeCustoms, ACompanyOrdersWithItsOwnMoneyInPlaceOfSupplies) {
    sim::WorldState state = Morning();
    const sim::Room& diner = *RoomOf(state, sim::RoomKind::Diner);
    const sim::EntityId room = diner.id;
    const sim::EntityId owner = diner.owner;
    // No meals in the city, and none on the way.
    std::erase_if(state.items, [](const sim::Item& item) { return item.kind == sim::ItemKind::Meal; });
    state.trade.stock = {};
    state.trade.deliveries.clear();
    sim::Organization& firm = *std::ranges::find(state.economy.organizations, owner, &sim::Organization::id);
    // Enough for four meals, their fee and the courier.
    const std::int64_t courier = state.trade.courierFee;
    state.economy.created += 24 + courier - firm.credits;
    firm.credits = 24 + courier;
    firm.goodsPaid = 0;
    firm.goodsFund = 12;
    sim::World world = Load(std::move(state));
    sim::TradeRules trade(world);
    ASSERT_EQ(sim::RulesOf(sim::ItemKind::Meal).basePrice, 5);
    trade.Order(true);
    // Bought, they wait at the counter for a courier. REQ-325
    const sim::EntityId counter = CustomsOf(world.State()).id;
    EXPECT_EQ(trade.Count(counter, {sim::ItemKind::Meal}), 4);
    ASSERT_EQ(world.State().trade.deliveries.size(), 1U);
    EXPECT_EQ(world.State().trade.deliveries.front().from, counter);
    EXPECT_EQ(world.State().trade.deliveries.front().to, room);
    EXPECT_EQ(world.State().trade.deliveries.front().price, 0) << "paid at customs";
    const sim::Organization& after = *std::ranges::find(world.State().economy.organizations, owner, &sim::Organization::id);
    EXPECT_EQ(after.credits, courier);
    EXPECT_EQ(after.goodsFund, 0);
    EXPECT_EQ(after.goodsPaid, 12) << "the part that was set aside stood for supplies already";
    trade.Order(true);
    EXPECT_EQ(trade.Count(counter, {sim::ItemKind::Meal}), 4) << "no money, no meals";
    trade.Put({.kind = sim::ItemKind::Meal, .count = 1, .owner = owner, .place = sim::ItemPlace::Room, .where = room});
    ASSERT_TRUE(trade.Serve(*RoomOf(world.State(), sim::RoomKind::Diner)));
    EXPECT_EQ(after.goodsFund, 6);
    EXPECT_TRUE(sim::ValidateWorldState(world.State()));
}

// FR-019: whoever bought goods pays that much less for supplies that day.
TEST(TradeCustoms, GoodsBoughtStandForSupplies) {
    std::int64_t supplies[2]{};
    for (const bool bought : {false, true}) {
        sim::WorldState state = Morning();
        for (sim::Organization& each : state.economy.organizations) {
            each.goodsPaid = bought && each.sector == sim::Sector::Utilities ? 1000000 : 0;
        }
        sim::World world = Load(std::move(state));
        world.RunFor(sim::kMinutesPerDay - sim::MinuteOfDay(world.CurrentTick()));
        supplies[bought ? 1 : 0] = world.State().history.back().counted.supplies;
    }
    EXPECT_LT(supplies[1], supplies[0]);
}

// What breaks at home is the residents' to replace: the landlord keeps nothing
// for it.
TEST(TradeCustoms, ABrokenPlateAtHomeIsNotTheLandlords) {
    staged::Stage stage;
    const sim::EntityId home = stage.Home();
    const sim::EntityId diner = stage.Venue(sim::RoomKind::Diner);
    stage.State().settings.items.platesPerSeat = 0;
    sim::World world = stage.Build();
    sim::TradeRules trade(world);
    const auto kept = [&] {
        std::int64_t sum = 0;
        for (const sim::Organization& each : world.State().economy.organizations) {
            sum += each.goodsFund + each.goodsPaid;
        }
        return sum;
    };
    for (const sim::EntityId place : {home, diner}) {
        trade.Put({.kind = sim::ItemKind::Plate, .count = 1, .owner = world.Rooms().Find(place)->room->owner,
                   .place = sim::ItemPlace::Room, .where = place});
        while (trade.WearOne(place, sim::ItemKind::Plate)) {
        }
        EXPECT_EQ(kept() > 0, place == diner);
    }
}

// SC-003: a town whose workshop makes next to nothing is supplied by customs.
TEST(TradeCustoms, ATownWithoutAFactoryServesItsGuests) {
    sim::SimSettings settings = sim::TownSettings();
    settings.goods.workPercent = 10000;
    sim::World town = sim::World::Generate({.seed = 1, .robots = 30, .settings = settings});
    std::int64_t served = 0;
    std::int64_t unserved = 0;
    std::int64_t importers = 0;
    for (int day = 0; day != 21; ++day) {
        town.RunFor(sim::kMinutesPerDay);
        served += town.State().trade.yesterday.guestsServed;
        unserved += town.State().trade.yesterday.guestsUnserved;
        importers += town.State().trade.yesterday.importers;
        // At midnight, for every owner: no credit against supplies piles up,
        // but for the orders and the last guest of this very minute.
        EXPECT_TRUE(std::ranges::all_of(town.State().economy.organizations,
                                        [](const sim::Organization& each) { return each.goodsPaid <= each.today.supplies + 10; }));
    }
    EXPECT_GT(importers, 0);
    EXPECT_GE(served * 100, (served + unserved) * 85) << served << " served, " << unserved << " not";
}

TEST(TradeCustoms, ALoadRefusesLessThanNothing) {
    const sim::WorldState state = Morning();
    ASSERT_TRUE(sim::ValidateWorldState(state));
    sim::WorldState shelf = state;
    shelf.trade.customs.front() = -1;
    EXPECT_FALSE(sim::ValidateWorldState(shelf));
    sim::WorldState fund = state;
    fund.economy.organizations.back().goodsFund = -1;
    EXPECT_FALSE(sim::ValidateWorldState(fund));
}

}  // namespace
