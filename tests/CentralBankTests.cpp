// The rate of the central bank (REQ-053).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>

#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

// The inflation target (task K, step K17): prices rising fast raise the policy
// rate, flat prices lower it toward the minimum.
// REQ-053
TEST(Economy, TheCentralBankSteersByThePriceIndex) {
    const auto rateAfterADay = [](std::int64_t indexStep) {
        sim::SimSettings settings;
        settings.economy.inflationTarget = 1;
        sim::World made = sim::World::Generate({.seed = 5, .robots = 100, .settings = settings});
        made.RunFor(40 * sim::kMinutesPerDay);
        sim::WorldState state = made.State();
        state.economy.policyRate = 20;
        for (std::size_t day = 0; day < state.history.size(); ++day) {
            state.history[day].priceIndex = 1000 + (static_cast<std::int64_t>(day) * indexStep);
        }
        auto world = sim::World::FromState(std::move(state));
        EXPECT_TRUE(world.has_value());
        world->RunFor(sim::kMinutesPerDay);
        return world->State().economy.policyRate;
    };
    EXPECT_GT(rateAfterADay(10), 20) << "prices rising ten per mille a day";
    EXPECT_LT(rateAfterADay(0), 20) << "flat prices";
}

// While the central bank need not create money, its rate falls.
TEST(Economy, TheCentralBankRateFallsWhileMoneyIsSteady) {
    // It falls for some days, and rises again once the bank has to help out.
    // Not in every city: some need the bank from the first days.
    int fell = 0;
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        sim::World world = sim::World::Generate({.seed = seed, .robots = 400});
        std::int64_t lowest = sim::kStartingPolicyRate;
        for (int day = 0; day != 6; ++day) {
            world.RunFor(sim::kMinutesPerDay);
            lowest = std::min(lowest, world.State().economy.policyRate);
        }
        fell += lowest < sim::kStartingPolicyRate ? 1 : 0;
        EXPECT_GE(world.State().economy.policyRate, static_cast<std::int64_t>(sim::SimSettings{}.economy.minPolicyRate));
        EXPECT_EQ(world.State().history.back().policyRate, world.State().economy.policyRate);
        EXPECT_TRUE(sim::ValidateWorldState(world.State()));
    }
    EXPECT_GE(fell, 3);
}
