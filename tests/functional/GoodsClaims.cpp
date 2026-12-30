// REQ-327
// Claims about the goods of whole cities (specs/012-goods-and-customs).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <mutex>
#include <string>

#include "Functional.hpp"
#include "mechapunk/sim/World.hpp"

namespace {

namespace sim = mechapunk::sim;

constexpr std::uint64_t kSeeds = 20;

std::int64_t InTheCity(const sim::WorldState& state) {
    std::int64_t count = 0;
    for (const sim::Item& item : state.items) {
        count += item.count;
    }
    return count;
}

// Runs a world day by day and checks that its goods add up every midnight.
void CheckDays(sim::World world, int days, functional::Problems& problems) {
    std::int64_t before = InTheCity(world.State());
    for (int day = 0; day != days && problems.Empty(); ++day) {
        // To the last minute of the day and one more: the books close in it.
        world.RunFor(sim::kMinutesPerDay - sim::MinuteOfDay(world.CurrentTick()));
        const sim::GoodsDay& goods = world.State().history.back().goods;
        const sim::GoodsDay today = sim::DayOf(world.State().trade.today, world.State().trade.stock);
        problems.Check(goods.stock == before + goods.all.Change(), "day " + std::to_string(day + 1) + ": the figures do not add up");
        problems.Check(InTheCity(world.State()) == goods.stock + today.all.Change(),
                       "day " + std::to_string(day + 1) + ": there are other goods than the figures say");
        before = goods.stock;
    }
}

// SC-004
TEST(GoodsClaims, GoodsAddUpEveryDay) {
    functional::ExpectHoldsOn("goods add up for 60 days in a town and 5 in a city", kSeeds, kSeeds, [](std::uint64_t seed) {
        functional::Problems problems;
        CheckDays(sim::World::Generate({.seed = seed, .robots = 30, .settings = sim::TownSettings()}), 60, problems);
        CheckDays(sim::World::Generate({.seed = seed, .robots = 2000}), 5, problems);
        return problems;
    });
}

// A town whose makers finish next to nothing lives off customs.
// SC-003
TEST(GoodsClaims, CustomsFeedsATownWithoutAFactory) {
    functional::ExpectHoldsOn("85% of guests served without a factory", kSeeds, kSeeds, [](std::uint64_t seed) {
        functional::Problems problems;
        sim::SimSettings settings = sim::TownSettings();
        settings.goods.workPercent = 10000;
        sim::World world = sim::World::Generate({.seed = seed, .robots = 30, .settings = settings});
        world.RunFor(30 * sim::kMinutesPerDay);
        std::int64_t served = 0;
        std::int64_t guests = 0;
        for (const sim::DailyStats& day : world.State().history) {
            served += day.goods.guestsServed;
            guests += day.goods.guestsServed + day.goods.guestsUnserved;
        }
        problems.Check(guests > 0 && served * 100 >= guests * 85, std::to_string(served) + " of " + std::to_string(guests) + " guests served");
        return problems;
    });
}

// Towns grow as they did before goods were paid for: 1,175 robots after 120
// days on average then, and 95% of that is enough. Towns differ by 180 robots,
// so it takes a hundred of them to tell.
// SC-006
TEST(GoodsClaims, TownsGrowAsBeforeGoods) {
    constexpr std::uint64_t kTowns = 100;
    std::mutex mutex;
    std::int64_t robots = 0;
    std::int64_t jobless = 0;
    functional::ExpectHoldsOn("a town of 120 days is valid", kTowns, kTowns, [&](std::uint64_t seed) {
        functional::Problems problems;
        sim::World world = sim::World::Generate({.seed = seed, .robots = 30, .settings = sim::TownSettings()});
        world.RunFor(120 * sim::kMinutesPerDay);
        const auto valid = sim::ValidateWorldState(world.State());
        problems.Check(valid.has_value(), valid ? "" : valid.error());
        const std::scoped_lock lock(mutex);
        robots += world.State().history.back().population;
        jobless += world.State().history.back().unemployed;
        return problems;
    });
    EXPECT_GE(robots, static_cast<std::int64_t>(kTowns) * 1175 * 95 / 100);
    EXPECT_LE(jobless * 100, robots * 5) << jobless << " of " << robots << " are out of work";
}

}  // namespace
