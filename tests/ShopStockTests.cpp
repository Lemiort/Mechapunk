// REQ-335: a shop stocks as much as its shelves hold, and buys what goes past
// a small shop's stock only from the city and with money to spare.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <utility>

#include "TradeRules.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/RoomUnits.hpp"

namespace {

namespace sim = mechapunk::sim;

constexpr sim::Good kSnack{sim::ItemKind::Snack};

std::int64_t Of(const std::vector<sim::GoodTarget>& targets, sim::Good good) {
    const auto found = std::ranges::find(targets, good, &sim::GoodTarget::good);
    return found != targets.end() ? found->count : 0;
}

struct BigShop {
    sim::EntityId building;
    sim::EntityId room;
    sim::EntityId owner;
    std::int64_t shelves{};
};

// The shop with the most shelves.
BigShop BiggestOf(const sim::WorldState& state) {
    BigShop best;
    for (const sim::Building& building : state.city.buildings) {
        for (const auto& [id, shelves] : mechapunk::ShopShelvesOf(building)) {
            if (shelves > best.shelves) {
                best = {building.id, id, std::ranges::find(building.rooms, id, &sim::Room::id)->owner, shelves};
            }
        }
    }
    return best;
}

// The city with nothing in that shop but `snacks` snacks and all it wants of
// the rest, its owner having `credits`, and the shop's orders of snacks.
std::int64_t Ordered(const sim::WorldState& city, const BigShop& shop, std::int64_t snacks, std::int64_t credits, bool abroad) {
    sim::WorldState state = city;
    state.trade.deliveries.clear();
    // Nothing else in the shop is short, and nobody else buys.
    std::erase_if(state.items, [&](const sim::Item& item) { return item.where == shop.room && item.kind == sim::ItemKind::Snack; });
    for (sim::Organization& each : state.economy.organizations) {
        const std::int64_t wanted = each.id == shop.owner ? credits : 0;
        state.economy.created += wanted - each.credits;
        each.credits = wanted;
    }
    auto loaded = sim::World::FromState(std::move(state));
    if (!loaded) {
        throw std::logic_error(loaded.error());
    }
    sim::TradeRules trade(*loaded);
    if (snacks > 0) {
        trade.Put({.kind = sim::ItemKind::Snack, .material = sim::RulesOf(sim::ItemKind::Snack).materials[0],
                   .count = static_cast<std::uint32_t>(snacks), .owner = shop.owner, .place = sim::ItemPlace::Room, .where = shop.room});
    }
    trade.Order(abroad);
    std::int64_t ordered = 0;
    for (const sim::Delivery& each : loaded->State().trade.deliveries) {
        ordered += each.to == shop.room && each.kind == sim::ItemKind::Snack ? each.count : 0;
    }
    return ordered;
}

}  // namespace

TEST(ShopStock, FollowsTheShelvesButForSmallShops) {
    const sim::ItemSettings settings;
    const sim::Room shop{.kind = sim::RoomKind::Shop};
    const std::int64_t small = settings.shopGoods;
    EXPECT_EQ(Of(sim::TargetsOf(settings, shop, 0), kSnack), small);
    EXPECT_EQ(Of(sim::TargetsOf(settings, shop, sim::kShelvesPerStock), kSnack), small);
    EXPECT_EQ(Of(sim::TargetsOf(settings, shop, 4 * sim::kShelvesPerStock), kSnack), 4 * small);
    for (const sim::GoodTarget& each : sim::TargetsOf(settings, shop, 4 * sim::kShelvesPerStock)) {
        EXPECT_EQ(each.least * 4, each.count);
    }
    // As much as fits on them: twelve cartons of ten a shelf.
    std::int64_t space = 0;
    for (const sim::GoodTarget& each : sim::TargetsOf(settings, shop, 40)) {
        space += each.count * sim::SpaceOf(each.good.kind);
    }
    EXPECT_LE(space, 40 * 120);
    EXPECT_GE(space, 40 * 90);
}

TEST(ShopStock, ANewCitysBigShopsStartHalfFullOrMore) {
    const sim::World world = sim::World::Generate({.seed = 1, .robots = 4000});
    int big = 0;
    for (const sim::Building& building : world.State().city.buildings) {
        for (const auto& [id, shelves] : mechapunk::ShopShelvesOf(building)) {
            std::int64_t snacks = 0;
            for (const sim::Item& item : world.State().items) {
                snacks += item.where == id && item.kind == sim::ItemKind::Snack ? item.count : 0;
            }
            const std::int64_t full = world.State().settings.items.shopGoods * std::max(shelves, sim::kShelvesPerStock) / sim::kShelvesPerStock;
            EXPECT_GE(snacks * 2, full) << building.name;
            EXPECT_LE(snacks, full) << building.name;
            big += shelves > 2 * sim::kShelvesPerStock ? 1 : 0;
        }
    }
    EXPECT_GT(big, 0);
}

TEST(ShopStock, WhatGoesPastASmallShopsStockIsBoughtWithMoneyToSpare) {
    const sim::World world = sim::World::Generate({.seed = 1, .robots = 4000});
    sim::WorldState city = world.State();
    const BigShop shop = BiggestOf(city);
    ASSERT_GT(shop.shelves, 2 * sim::kShelvesPerStock);
    const std::int64_t least = city.settings.items.shopGoods;
    const std::int64_t full = least * shop.shelves / sim::kShelvesPerStock;
    // Makers' goods for all.
    for (const sim::Building& building : city.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (sim::MakesGoods(room)) {
                city.items.push_back({.id = city.itemIds.Allocate(), .kind = sim::ItemKind::Snack,
                                      .material = sim::RulesOf(sim::ItemKind::Snack).materials[0], .count = 5000,
                                      .owner = room.owner, .place = sim::ItemPlace::Room, .where = room.id});
            }
        }
    }
    EXPECT_EQ(Ordered(city, shop, 0, 1000000, false), full);
    EXPECT_EQ(Ordered(city, shop, least, 1000000, false), full - least);
    // Just enough for its bills: what it needs, and no more.
    EXPECT_EQ(Ordered(city, shop, least, 60, false), 0);
    EXPECT_GT(Ordered(city, shop, 0, 60, false), 0);
}

TEST(ShopStock, ABigShopTakesWhatItNeedsAndLeavesTheRestToEmptierOnes) {
    const sim::World world = sim::World::Generate({.seed = 1, .robots = 4000});
    sim::WorldState state = world.State();
    const BigShop big = BiggestOf(state);
    const std::int64_t least = state.settings.items.shopGoods;
    ASSERT_GT(big.shelves, 4 * sim::kShelvesPerStock);
    // One maker has twice what a small shop stocks; another shop has a fifth
    // of it, all others are full.
    std::erase_if(state.items, [](const sim::Item& item) { return item.kind == sim::ItemKind::Snack; });
    state.trade.deliveries.clear();
    const auto put = [&](const sim::Room& room, std::int64_t count) {
        state.items.push_back({.id = state.itemIds.Allocate(), .kind = sim::ItemKind::Snack,
                               .material = sim::RulesOf(sim::ItemKind::Snack).materials[0], .count = static_cast<std::uint32_t>(count),
                               .owner = room.owner, .place = sim::ItemPlace::Room, .where = room.id});
    };
    sim::EntityId other;
    bool made = false;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Shop && room.id != big.room) {
                put(room, other == sim::EntityId{} ? least / 5 : 100000);
                other = other == sim::EntityId{} ? room.id : other;
            } else if (sim::MakesGoods(room) && !made) {
                put(room, 2 * least);
                made = true;
            } else if (sim::IsOffice(room)) {
                put(room, 100000);  // REQ-339
            }
        }
    }
    ASSERT_TRUE(made);
    for (sim::Organization& each : state.economy.organizations) {
        each.credits += 100000;
        state.economy.created += 100000;
    }
    auto loaded = sim::World::FromState(std::move(state));
    ASSERT_TRUE(loaded) << loaded.error();
    sim::TradeRules(*loaded).Order(false);
    std::int64_t toBig = 0;
    std::int64_t toOther = 0;
    for (const sim::Delivery& each : loaded->State().trade.deliveries) {
        if (each.kind == sim::ItemKind::Snack) {
            toBig += each.to == big.room ? each.count : 0;
            toOther += each.to == other ? each.count : 0;
        }
    }
    // The smaller is served in full before the big one gets more than its least.
    EXPECT_GE(toOther, least - (least / 5));
    EXPECT_EQ(toBig + toOther, 2 * least);
}

TEST(ShopStock, NothingPastItComesFromAbroad) {
    const sim::World world = sim::World::Generate({.seed = 1, .robots = 4000});
    sim::WorldState city = world.State();
    const BigShop shop = BiggestOf(city);
    // No snack in any store but on customs' shelf.
    std::erase_if(city.items, [](const sim::Item& item) { return item.kind == sim::ItemKind::Snack; });
    const std::int64_t least = city.settings.items.shopGoods;
    EXPECT_EQ(Ordered(city, shop, least, 1000000, true), 0);
}

TEST(ShopStock, AReloadedCityWantsTheSame) {
    sim::World world = sim::World::Generate({.seed = 2, .robots = 3000});
    world.RunFor(sim::kMinutesPerDay);
    auto again = sim::World::FromState(world.State());
    ASSERT_TRUE(again) << again.error();
    world.RunFor(sim::kMinutesPerDay);
    again->RunFor(sim::kMinutesPerDay);
    EXPECT_EQ(world.State().trade.deliveries.size(), again->State().trade.deliveries.size());
    EXPECT_EQ(sim::CountStock(world.State()), sim::CountStock(again->State()));
}
