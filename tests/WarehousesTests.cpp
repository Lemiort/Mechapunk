// Warehouses as a business: the size that pays, their books, when one opens and
// when it closes (REQ-330).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "Staged.hpp"
#include "TradeRules.hpp"
#include "mechapunk/sim/Warehouses.hpp"
#include "mechapunk/sim/World.hpp"

namespace {

namespace sim = mechapunk::sim;

constexpr std::int64_t kPlaceCost = 67;

sim::WarehouseMarket MarketOf(std::int64_t units) { return {.units = units, .cost = units * 7 / 2, .income = units / 2}; }

std::optional<sim::WarehousePlan> Best(const sim::WarehouseMarket& market) {
    return sim::BestWarehouse(market, sim::GoodsSettings{}, sim::ConstructionSettings{}, kPlaceCost);
}

const sim::Building* WarehouseOf(const sim::WorldState& state) {
    const auto found = std::ranges::find(state.city.buildings, sim::BuildingStyle::Warehouse, &sim::Building::style);
    return found != state.city.buildings.end() ? &*found : nullptr;
}

std::int64_t PlacesOf(const sim::Building& building) {
    std::int64_t places = 0;
    for (const sim::Room& room : building.rooms) {
        places += sim::IsWarehouse(room) ? room.capacity : 0;
    }
    return places;
}

sim::World Loaded(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    if (!world) {
        throw std::logic_error(world.error());
    }
    return std::move(*world);
}

// A city with one warehouse at least.
const sim::WorldState& City() {
    static const sim::WorldState state = sim::World::Generate({.seed = 1, .robots = 2500}).State();
    return state;
}

TEST(Warehouses, NoneWhereTheTradeIsTooSmall) {
    EXPECT_FALSE(Best({}));
    EXPECT_FALSE(Best(MarketOf(300)));
    EXPECT_TRUE(Best(MarketOf(3000)));
    // Nor where what is left of the margin does not pay the staff.
    EXPECT_FALSE(Best({.units = 3000, .cost = 10000, .income = 300}));
    // A profit too small to pay back the building and the first goods.
    EXPECT_FALSE(Best({.units = 3000, .cost = 1000000, .income = 1500}));
}

TEST(Warehouses, TheSizeFollowsTheTrade) {
    const sim::GoodsSettings goods;
    std::uint32_t before = 0;
    for (const std::int64_t units : {2500, 6000, 12000, 30000}) {
        const auto plan = Best(MarketOf(units));
        ASSERT_TRUE(plan) << units;
        EXPECT_GT(plan->places, before) << units;
        before = plan->places;
        EXPECT_EQ(plan->places, sim::RacksOfLot(plan->lot) / goods.racksPerWorker);
        // Hands for nearly all of it, and for little more.
        const std::int64_t handled = sim::HandledBy(goods, plan->places);
        EXPECT_NEAR(static_cast<double>(handled), static_cast<double>(units), 600.0) << units;
        EXPECT_GT(plan->profit, 0);
        EXPECT_GT(plan->stock, 0);
    }
}

TEST(Warehouses, ACityHasThoseThatPay) {
    // Too few robots to feed one.
    EXPECT_EQ(WarehouseOf(sim::World::Generate({.seed = 1, .robots = 400}).State()), nullptr);
    const sim::GoodsSettings goods;
    for (std::uint64_t seed = 1; seed <= 3; ++seed) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 6000});
        std::int64_t places = 0;
        for (const sim::Building& building : world.State().city.buildings) {
            if (building.style != sim::BuildingStyle::Warehouse) {
                continue;
            }
            const mechapunk::Lot lot{.width = building.lotWidth, .depth = building.lotDepth};
            EXPECT_EQ(PlacesOf(building), sim::RacksOfLot(lot) / goods.racksPerWorker) << building.name;
            for (const sim::Room& room : building.rooms) {
                EXPECT_EQ(sim::RoomForGoods(goods, room), room.capacity * goods.racksPerWorker * sim::kUnitsPerRack);
            }
            places += PlacesOf(building);
        }
        // Together they have hands for most of the trade, and for no more than a
        // smallest one beyond it.
        const std::int64_t units = sim::ExpectedMarket(goods, sim::DeliverySettings{}, 6000).units;
        EXPECT_GE(sim::HandledBy(goods, places) * 10, units * 6) << seed;
        EXPECT_LE(sim::HandledBy(goods, places), units + sim::HandledBy(goods, 8)) << seed;
        EXPECT_TRUE(sim::ValidateWorldState(world.State()));
    }
}

// A diner, a maker and a warehouse with one worker, whose goods cost a fifth more.
struct Scene {
    staged::Stage stage{1, 9 * sim::kMinutesPerHour};
    sim::EntityId diner = stage.Venue(sim::RoomKind::Diner, 10);
    sim::EntityId factory = stage.Workspace();
    sim::EntityId racks = stage.Workspace();
    sim::EntityId packer;

    explicit Scene(bool staffed = true) {
        for (sim::Building& building : stage.State().city.buildings) {
            for (sim::Room& room : building.rooms) {
                room.name = room.id == factory ? "Production Line 1-01" : room.id == racks ? "Pallet Racks 1-01" : room.name;
            }
        }
        stage.State().settings.items.platesPerSeat = 0;
        if (staffed) {
            packer = stage.Robot({.name = "Packer", .home = stage.Home(), .job = racks, .at = racks,
                                  .activity = sim::RobotActivity::Working, .holdUntil = 17 * sim::kMinutesPerHour});
            stage.RobotOf(packer).shiftStartsAt = 9 * sim::kMinutesPerHour;
        }
    }
    sim::World Build() {
        sim::WorldState state = stage.Build().State();
        for (sim::Organization& each : state.economy.organizations) {
            each.credits += 10000;
            state.economy.created += 10000;
        }
        sim::World world = Loaded(std::move(state));
        sim::TradeRules trade(world);
        while (trade.TakeOne(diner, {sim::ItemKind::Meal})) {
        }
        for (const sim::EntityId room : {factory, racks}) {
            trade.Put({.kind = sim::ItemKind::Meal, .material = sim::Material::Synthfood, .count = 500,
                       .owner = world.Rooms().Find(room)->room->owner, .place = sim::ItemPlace::Room, .where = room});
        }
        trade.StartBooks();
        return world;
    }
};

std::int64_t OrderedFrom(const sim::World& world, sim::EntityId room) {
    std::int64_t count = 0;
    for (const sim::Delivery& each : world.State().trade.deliveries) {
        count += each.from == room ? each.count : 0;
    }
    return count;
}

TEST(Warehouses, TheStaffSendOutOnlySoMuch) {
    for (const std::int64_t hands : {0, 50, 300}) {
        Scene scene(hands != 0);
        scene.stage.State().settings.goods.warehouseUnitsPerWorker = std::max<std::int64_t>(1, hands);
        sim::World world = scene.Build();
        sim::TradeRules(world).Order(false);
        const std::int64_t sent = std::min<std::int64_t>(hands, 90);
        EXPECT_EQ(OrderedFrom(world, scene.racks), sent);
        EXPECT_EQ(OrderedFrom(world, scene.factory), 90 - sent) << "the maker sells the rest";
        const sim::Trade& trade = world.State().trade;
        EXPECT_EQ(trade.missedUnits, 90 - sent);
        EXPECT_EQ(trade.missedIncome > 0, sent != 90);
        if (sent > 0) {
            ASSERT_EQ(trade.warehouses.size(), 1U);
            EXPECT_EQ(trade.warehouses.front().today.sent, sent);
        }
    }
}

// What a real day of deliveries and wages puts into the books.
TEST(Warehouses, TheBooksFollowWhatIsPaid) {
    Scene scene;
    const sim::EntityId depot = scene.stage.Venue(sim::RoomKind::CourierDepot, 2);
    const sim::EntityId courier = scene.stage.Robot({.name = "Runner", .home = scene.stage.Home(), .job = depot, .at = depot,
                                                     .activity = sim::RobotActivity::Working, .holdUntil = 9 * sim::kMinutesPerHour});
    scene.stage.RobotOf(courier).shiftStartsAt = 7 * sim::kMinutesPerHour;
    // The city eats enough for the warehouse to want more.
    scene.stage.State().trade.yesterday.Of(sim::ItemKind::Meal).used = 300;
    sim::World world = scene.Build();
    const std::int64_t before = world.FindOrganization(world.Rooms().Find(scene.racks)->room->owner)->today.wages;
    world.RunFor(14 * sim::kMinutesPerHour);
    const sim::Trade& trade = world.State().trade;
    ASSERT_EQ(trade.warehouses.size(), 1U);
    const sim::WarehouseDay& day = trade.warehouses.front().today;
    const std::int64_t unit = sim::PriceOf(sim::Item{.kind = sim::ItemKind::Meal});
    const std::int64_t margin = sim::FeeOn(unit, world.State().settings.goods.warehouseMarginPercent);
    EXPECT_GT(day.sales, 0);
    EXPECT_EQ(day.sales % (unit + margin), 0);
    EXPECT_EQ(day.income, day.sales / (unit + margin) * margin);
    EXPECT_GT(day.fees, 0);
    EXPECT_LT(day.fees, trade.today.courierFees) << "the diner pays for its own";
    EXPECT_EQ(day.fees % trade.courierFee, 0);
    EXPECT_GT(day.wages, 0);
    EXPECT_EQ(day.wages, world.FindOrganization(world.Rooms().Find(scene.racks)->room->owner)->today.wages - before);
}

// The night's review of a city whose warehouse has these books.
sim::World Reviewed(sim::WorldState state, const sim::WarehouseBooks& books) {
    state.trade.warehouses = {books};
    sim::World world = Loaded(std::move(state));
    sim::TradeRules(world).ReviewWarehouses();
    return world;
}

TEST(Warehouses, OneThatLosesMoneyForWeeksCloses) {
    sim::WorldState state = City();
    const sim::EntityId id = WarehouseOf(state)->id;
    // Only the one.
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (building.id != id && sim::IsWarehouse(room)) {
                room.name = "Office Floor";
            }
        }
    }
    const auto nights = static_cast<std::uint32_t>(state.settings.goods.warehouseCloseNights);
    const auto closes = [&](std::int64_t average, std::uint32_t losses) {
        const sim::World world = Reviewed(state, {.building = id, .profitAverage = average, .nights = 60, .lossNights = losses});
        return world.State().trade.warehouses.front().closing;
    };
    EXPECT_TRUE(closes(-500, nights - 1));
    EXPECT_FALSE(closes(-500, nights - 2));
    EXPECT_FALSE(closes(500, nights - 1));

    // Closing, it buys nothing, and once empty its building comes down.
    sim::World world = Reviewed(state, {.building = id, .profitAverage = -500, .nights = 60, .closing = true});
    const sim::Room& racks = *std::ranges::find_if(WarehouseOf(world.State())->rooms, sim::IsWarehouse);
    EXPECT_TRUE(sim::TradeRules(world).WarehouseTargets(racks).empty());
    ASSERT_TRUE(world.ItemsAt(racks.id).empty()) << "a new city's warehouse starts empty";
    const auto project = std::ranges::find(world.State().projects, id, &sim::Project::building);
    ASSERT_NE(project, world.State().projects.end());
    EXPECT_EQ(project->kind, sim::ProjectKind::Demolish);
    EXPECT_EQ(project->reason, sim::ProjectReason::Redevelopment);
    for (int day = 0; day < 6; ++day) {
        world.RunFor(sim::kMinutesPerDay);
        const auto valid = sim::ValidateWorldState(world.State());
        ASSERT_TRUE(valid) << valid.error();
    }
    EXPECT_FALSE(std::ranges::contains(world.State().city.buildings, id, &sim::Building::id));
    EXPECT_TRUE(std::ranges::none_of(world.State().trade.warehouses, [&](const auto& each) { return each.building == id; }));
}

TEST(Warehouses, AClosingOneSellsWhatItHasFirst) {
    sim::WorldState state = City();
    const sim::EntityId id = WarehouseOf(state)->id;
    const sim::Room racks = *std::ranges::find_if(WarehouseOf(state)->rooms, sim::IsWarehouse);
    for (const std::uint32_t nights : {3U, 40U}) {
        sim::World world = Loaded(state);
        sim::TradeRules(world).Put({.kind = sim::ItemKind::Meal, .material = sim::Material::Synthfood, .count = 100, .owner = racks.owner,
                                    .place = sim::ItemPlace::Room, .where = racks.id});
        sim::WorldState stocked = world.State();
        stocked.trade.warehouses = {{.building = id, .nights = nights, .closing = true}};
        auto kept = sim::World::FromState(std::move(stocked));
        ASSERT_TRUE(kept) << kept.error();
        sim::TradeRules(*kept).ReviewWarehouses();
        EXPECT_EQ(std::ranges::contains(kept->State().projects, id, &sim::Project::building), nights == 40);
    }
}

// The trade past the warehouses is averaged night by night, and it must last.
TEST(Warehouses, TheTradeMustLastForNights) {
    sim::WorldState state = sim::World::Generate({.seed = 1, .robots = 400}).State();
    for (sim::Organization& each : state.economy.organizations) {
        if (each.sector == sim::Sector::Industry) {
            state.economy.created += 1000000 - each.credits;
            each.credits = 1000000;
        }
    }
    const auto night = [&](std::int64_t units) {
        state.trade.missedUnits = units;
        state.trade.missedIncome = units * 7 / 10;
        sim::World world = Loaded(state);
        sim::TradeRules(world).ReviewWarehouses();
        state = world.State();
        EXPECT_EQ(state.trade.missedUnits, 0);
        EXPECT_EQ(state.trade.missedIncome, 0);
    };
    night(21000);
    EXPECT_EQ(state.trade.missedUnitsAverage, 3000);
    EXPECT_EQ(state.trade.missedIncomeAverage, 2100);
    std::int64_t last = state.trade.warehouseNights;
    for (int each = 0; each < 4; ++each) {
        night(21000);
        EXPECT_EQ(state.trade.warehouseNights, last + 1);
        last = state.trade.warehouseNights;
    }
    for (int each = 0; each < 25; ++each) {
        night(0);
    }
    EXPECT_EQ(state.trade.warehouseNights, 0);
}

// A city that has bought much past its warehouses for a week gets another, of
// the size that pays, if a company has the money for its first goods.
TEST(Warehouses, OneOpensWhereItWouldPay) {
    for (const bool rich : {false, true}) {
        sim::WorldState state = sim::World::Generate({.seed = 1, .robots = 400}).State();
        state.settings.construction.streakNights = 1;
        state.settings.city.freePlotsMin = 1;
        state.trade.missedUnitsAverage = 20000;
        state.trade.missedIncomeAverage = 14000;
        for (sim::Organization& each : state.economy.organizations) {
            if (each.sector == sim::Sector::Industry) {
                const std::int64_t credits = rich ? 1000000 : 0;
                state.economy.created += credits - each.credits;
                each.credits = credits;
            }
        }
        sim::World world = Loaded(std::move(state));
        world.RunFor(sim::kMinutesPerDay);
        const auto site = std::ranges::find(world.State().projects, sim::ProjectReason::WarehousePays, &sim::Project::reason);
        ASSERT_EQ(site != world.State().projects.end(), rich);
        if (!rich) {
            continue;
        }
        const sim::EntityId id = site->building;
        world.RunFor(3 * sim::kMinutesPerDay);
        const auto building = std::ranges::find(world.State().city.buildings, id, &sim::Building::id);
        ASSERT_NE(building, world.State().city.buildings.end());
        EXPECT_EQ(building->style, sim::BuildingStyle::Warehouse);
        EXPECT_GT(PlacesOf(*building), 8);
        EXPECT_EQ(PlacesOf(*building), sim::RacksOfLot({.width = building->lotWidth, .depth = building->lotDepth}) /
                                           world.State().settings.goods.racksPerWorker);
        const auto valid = sim::ValidateWorldState(world.State());
        EXPECT_TRUE(valid) << valid.error();
    }
}

}  // namespace
