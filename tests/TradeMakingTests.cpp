// What foundries, assembly lines and factories make (REQ-324).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

#include "Staged.hpp"
#include "TradeRules.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/Wardrobe.hpp"
#include "mechapunk/sim/World.hpp"

namespace {

namespace sim = mechapunk::sim;

constexpr sim::Tick kNine = 9 * sim::kMinutesPerHour;

// A factory with `hands` on shift since eight, and a diner that wants meals
// and plates. It is nine, on the hour.
struct Scene {
    staged::Stage stage{1, kNine};
    sim::EntityId diner = stage.Venue(sim::RoomKind::Diner);
    sim::EntityId factory;

    explicit Scene(int hands) {
        const sim::EntityId home = stage.Home(8, sim::ApartmentClass::Dorm);
        factory = stage.Workspace();
        RoomOf(factory).name = "Production Line 1-01";
        for (int n = 0; n != hands; ++n) {
            const sim::EntityId id = stage.Robot({.name = "Hand " + std::to_string(n), .home = home, .job = factory, .at = factory,
                                                  .activity = sim::RobotActivity::Working,
                                                  .holdUntil = stage.Start() + sim::kMinutesPerDay});
            stage.RobotOf(id).shiftStartsAt = kNine - sim::kMinutesPerHour;
        }
    }
    sim::Room& RoomOf(sim::EntityId id) {
        for (sim::Building& building : stage.State().city.buildings) {
            for (sim::Room& room : building.rooms) {
                if (room.id == id) {
                    return room;
                }
            }
        }
        throw std::logic_error("no such room");
    }
};

const sim::Room& In(const sim::World& world, sim::EntityId id) { return *world.Rooms().Find(id)->room; }

std::int64_t Made(const sim::World& world) {
    std::int64_t made = 0;
    for (const sim::GoodsCount& count : world.State().trade.today.kinds) {
        made += count.made;
    }
    return made;
}

TEST(TradeMaking, ThreeKindsOfWorkspaceMakeGoods) {
    sim::Room room{.kind = sim::RoomKind::Workspace};
    for (const auto& [name, makes] : {std::pair{"Smelting Bay 1-01", true}, std::pair{"Assembly Cell 2-03", true},
                                      std::pair{"Production Line 1-02", true}, std::pair{"Office Floor 3-01", false},
                                      std::pair{"Service Bay 1-01", false}, std::pair{"Pallet Racks 1-01", false}}) {
        room.name = name;
        EXPECT_EQ(sim::MakesGoods(room), makes) << name;
    }
    room.name = "Smelting Bay 1-01";
    room.kind = sim::RoomKind::VacantStore;
    EXPECT_FALSE(sim::MakesGoods(room));
    for (const sim::ItemKind kind : {sim::ItemKind::Knife, sim::ItemKind::Pipe, sim::ItemKind::Pistol, sim::ItemKind::Bag,
                                     sim::ItemKind::Parcel, sim::ItemKind::Garment}) {
        EXPECT_EQ(sim::WorkOf(kind), 0);
    }
}

// FR-010: units against hours.
TEST(TradeMaking, GoodsFollowTheHoursWorked) {
    for (const int hands : {1, 2, 4}) {
        Scene scene(hands);
        scene.stage.State().settings.items.platesPerSeat = 0;
        scene.stage.State().settings.goods.batchUnits = 5;
        scene.stage.State().settings.goods.makerStorage = 10000;
        sim::World world = scene.stage.Build();
        sim::TradeRules trade(world);
        for (int hour = 0; hour != 4; ++hour) {
            trade.MakeGoods();
        }
        // A meal takes 8 minutes, five meals 40.
        EXPECT_EQ(Made(world), hands * 4 * 60 / 40 * 5);
        EXPECT_EQ(trade.Count(scene.factory, {sim::ItemKind::Meal}), Made(world));
        EXPECT_EQ(world.State().trade.batches.at(0).madeToday, Made(world));
    }
}

TEST(TradeMaking, NobodyAtWorkMakesNothing) {
    Scene scene(0);
    sim::World world = scene.stage.Build();
    sim::TradeRules(world).MakeGoods();
    EXPECT_TRUE(world.State().trade.batches.empty());

    Scene early(1);  // At work before its shift begins: not yet.
    early.stage.RobotOf(early.stage.State().robots.front().id).shiftStartsAt = kNine;
    sim::World waiting = early.stage.Build();
    sim::TradeRules(waiting).MakeGoods();
    EXPECT_TRUE(waiting.State().trade.batches.empty());
}

// FR-011: what the city is shortest of against its targets.
TEST(TradeMaking, TheScarcestIsMadeFirst) {
    for (const bool mealsShort : {true, false}) {
        Scene scene(1);
        sim::World world = scene.stage.Build();
        sim::TradeRules trade(world);
        while (trade.TakeOne(scene.diner, {mealsShort ? sim::ItemKind::Meal : sim::ItemKind::Plate})) {
        }
        trade.MakeGoods();
        const sim::Batch& batch = world.State().trade.batches.at(0);
        EXPECT_EQ(batch.kind, mealsShort ? sim::ItemKind::Meal : sim::ItemKind::Plate);
        EXPECT_EQ(batch.minutesDone, 60);
        EXPECT_EQ(batch.units, world.State().settings.goods.batchUnits);
    }
}

// FR-013: a full maker stops, and goes on when something has left.
TEST(TradeMaking, AFullMakerStops) {
    Scene scene(4);
    scene.stage.State().settings.items.platesPerSeat = 0;
    scene.stage.State().settings.goods.makerStorage = 80;
    sim::World world = scene.stage.Build();
    sim::TradeRules trade(world);
    for (int hour = 0; hour != 10; ++hour) {
        trade.MakeGoods();
    }
    EXPECT_EQ(trade.StorageUsed(In(world, scene.factory)), 80);
    EXPECT_EQ(Made(world), 80);
    for (int n = 0; n != 40; ++n) {
        ASSERT_TRUE(trade.TakeOne(scene.factory, {sim::ItemKind::Meal}));
    }
    trade.MakeGoods();
    trade.MakeGoods();
    EXPECT_EQ(Made(world), 120);
}

// FR-012: who made it, when, and how well.
TEST(TradeMaking, GoodsNameTheirMaker) {
    Scene scene(4);
    sim::World world = scene.stage.Build();
    sim::TradeRules trade(world);
    for (int hour = 0; hour != 4; ++hour) {
        trade.MakeGoods();
    }
    ASSERT_FALSE(trade.At(scene.factory).empty());
    for (const std::uint32_t at : trade.At(scene.factory)) {
        const sim::Item& item = world.State().items.at(at);
        EXPECT_EQ(item.maker, scene.factory);
        EXPECT_EQ(item.madeAt, world.CurrentTick());
        EXPECT_EQ(item.owner, In(world, scene.factory).owner);
    }
}

// FR-012: better hands make more fine things; nobody makes junk.
TEST(TradeMaking, QualityFollowsTheJobLevel) {
    std::int64_t better[2]{};
    for (const int level : {0, 3}) {
        Scene scene(1);
        scene.stage.State().robots.front().jobLevel = static_cast<std::uint8_t>(level);
        scene.stage.State().settings.goods.batchUnits = 1;
        scene.stage.State().settings.goods.makerStorage = 100000;
        sim::World world = scene.stage.Build();
        sim::TradeRules trade(world);
        for (int hour = 0; hour != 100; ++hour) {
            trade.MakeGoods();
        }
        for (const std::uint32_t at : trade.At(scene.factory)) {
            const sim::Item& item = world.State().items.at(at);
            ASSERT_GE(item.quality, sim::Quality::Plain);
            better[level == 3 ? 1 : 0] += item.quality > sim::Quality::Plain ? item.count : 0;
        }
    }
    EXPECT_GT(better[0], 0);
    EXPECT_GT(better[1], 2 * better[0]);
}

// A thing too dear for the buyer does not hide a cheaper one behind it.
TEST(TradeMaking, ADearThingHidesNoCheaperOne) {
    Scene scene(0);
    scene.stage.State().settings.items.platesPerSeat = 0;
    sim::World world = scene.stage.Build();
    sim::TradeRules trade(world);
    const auto meal = [&](sim::Quality quality) {
        return sim::Item{.kind = sim::ItemKind::Meal, .material = sim::Material::Synthfood, .quality = quality,
                         .owner = In(world, scene.factory).owner, .place = sim::ItemPlace::Room, .where = scene.factory};
    };
    trade.Put(meal(sim::Quality::Masterwork));  // 25 credits.
    trade.Put(meal(sim::Quality::Plain));       // 5.
    sim::TradeRules::Sales sales;
    EXPECT_EQ(trade.BuyMade(In(world, scene.diner), {{sim::ItemKind::Meal}, 2}, {&In(world, scene.factory)}, 9, sales), 5);
    EXPECT_EQ(trade.Count(scene.factory, {sim::ItemKind::Meal}), 1);
}

// FR-008, FR-013: the city's goods before those from abroad, and the maker is
// paid their price.
TEST(TradeMaking, ABuyerPaysTheMakerBeforeCustoms) {
    Scene scene(4);
    scene.stage.State().settings.items.platesPerSeat = 0;
    sim::World world = scene.stage.Build();
    sim::TradeRules trade(world);
    trade.MakeGoods();
    trade.MakeGoods();
    const std::int64_t made = Made(world);
    ASSERT_GT(made, 10);
    for (int n = 0; n != 10; ++n) {
        ASSERT_TRUE(trade.TakeOne(scene.diner, {sim::ItemKind::Meal}));
    }
    const sim::EntityId seller = In(world, scene.factory).owner;
    const sim::EntityId buyer = In(world, scene.diner).owner;
    ASSERT_NE(seller, buyer);
    const auto credits = [&](sim::EntityId id) {
        return std::ranges::find(world.State().economy.organizations, id, &sim::Organization::id)->credits;
    };
    const std::int64_t sellerHad = credits(seller);
    const std::int64_t buyerHad = credits(buyer);
    trade.Order(true);
    const sim::GoodsBooks& books = world.State().trade.today;
    EXPECT_EQ(books.Of(sim::ItemKind::Meal).delivered, 10);
    EXPECT_EQ(books.Of(sim::ItemKind::Meal).imported, 0);
    EXPECT_GE(books.makerIncome, 10 * 5);
    EXPECT_EQ(credits(seller) - sellerHad, books.makerIncome);
    EXPECT_EQ(buyerHad - credits(buyer), books.makerIncome);
    EXPECT_EQ(trade.Count(scene.factory, {sim::ItemKind::Meal}), made - 10);
    // Its own goods still name the maker.
    EXPECT_TRUE(std::ranges::any_of(trade.At(scene.diner),
                                    [&](std::uint32_t at) { return world.State().items.at(at).maker == scene.factory; }));
}

// The maker's own tools are not for sale.
TEST(TradeMaking, AMakerKeepsItsTools) {
    Scene scene(0);
    scene.RoomOf(scene.factory).name = "Smelting Bay 1-01";
    const sim::EntityId other = scene.stage.Workspace();
    scene.RoomOf(other).name = "Smelting Bay 2-01";
    sim::World world = scene.stage.Build();
    sim::TradeRules trade(world);
    trade.Order(true);
    // Another foundry has lost its welders, and customs is closed.
    while (trade.TakeOne(other, {sim::ItemKind::Welder})) {
    }
    trade.Order(false);
    EXPECT_EQ(trade.Count(other, {sim::ItemKind::Welder}), 0);
    const sim::Room& bay = In(world, scene.factory);
    EXPECT_EQ(trade.Count(bay.id, {sim::ItemKind::Welder}), bay.capacity);
    EXPECT_EQ(trade.Spare(bay, {sim::ItemKind::Welder}), 0);
    EXPECT_EQ(trade.StorageUsed(bay), 0);
}

// A batch goes on after loading, and a broken one does not load.
TEST(TradeMaking, ABatchIsSaved) {
    Scene scene(1);
    sim::World world = scene.stage.Build();
    sim::TradeRules(world).MakeGoods();
    sim::WorldState state = world.State();
    ASSERT_EQ(state.trade.batches.size(), 1U);
    EXPECT_TRUE(sim::ValidateWorldState(state));
    // A torso half done, with its design.
    const auto torso = std::ranges::find(sim::Designs(), sim::WardrobeSlot::Torso, &sim::Design::slot);
    state.trade.batches.front() = {.room = scene.factory, .kind = sim::ItemKind::BodyPart, .design = std::string{torso->name},
                                   .units = 4, .minutesDone = 100, .madeToday = 3};
    const auto json = sim::SerializeWorld(state);
    ASSERT_TRUE(json);
    const auto loaded = sim::DeserializeWorld(*json);
    ASSERT_TRUE(loaded) << loaded.error();
    EXPECT_EQ(loaded->trade, state.trade);
    auto first = sim::World::FromState(state);
    auto second = sim::World::FromState(*loaded);
    ASSERT_TRUE(first && second);
    for (sim::World* each : {&*first, &*second}) {
        each->RunFor(4 * sim::kMinutesPerHour);
    }
    EXPECT_GT(first->State().trade.batches.front().minutesDone, 100);
    EXPECT_EQ(first->State().trade, second->State().trade);
    sim::WorldState wrong = state;
    wrong.trade.batches.front().room = scene.diner;
    EXPECT_FALSE(sim::ValidateWorldState(wrong));
    wrong = state;
    wrong.trade.batches.front().kind = sim::ItemKind::Pistol;
    EXPECT_FALSE(sim::ValidateWorldState(wrong));
    wrong = state;
    wrong.trade.batches.push_back(state.trade.batches.front());
    EXPECT_FALSE(sim::ValidateWorldState(wrong));
}

// A town makes its own goods from the first day.
TEST(TradeMaking, ATownMakesGoodsAndTheBooksBalance) {
    sim::World town = sim::World::Generate({.seed = 6, .robots = 30, .settings = sim::TownSettings()});
    std::int64_t made = 0;
    std::int64_t delivered = 0;
    for (int day = 0; day != 10; ++day) {
        const sim::StockCounts before = town.State().trade.stock;
        town.RunFor(sim::kMinutesPerDay);
        for (std::size_t kind = 0; kind != sim::kItemKindCount; ++kind) {
            const sim::GoodsCount& count = town.State().trade.yesterday.kinds.at(kind);
            EXPECT_EQ(town.State().trade.stock.at(kind), before.at(kind) + count.Change());
            made += count.made;
            delivered += count.delivered;
        }
    }
    EXPECT_GT(made, 0);
    EXPECT_GT(delivered, 0);
    EXPECT_TRUE(sim::ValidateWorldState(town.State()));
}

}  // namespace
