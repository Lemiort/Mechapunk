// REQ-289
// Parks follow the lots, and only those beside a change (ParkPlan.hpp).

#include <gtest/gtest.h>

#include <algorithm>
#include <set>
#include <vector>

#include "ParkPlan.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Random.hpp"

using namespace mechapunk;

namespace {

sim::City SmallCity() {
    sim::Pcg32 random = sim::Pcg32::FromSeed(1);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity({.residents = 1000}, random, ids);
}

// Every park of the plan, by square.
std::vector<std::vector<std::int64_t>> All(const ParkPlan& plan) {
    std::vector<std::vector<std::int64_t>> all;
    for (std::int32_t x = -20; x < 20; ++x) {
        for (std::int32_t z = -20; z < 20; ++z) {
            for (const ParkLot& park : plan.In({x, z})) {
                all.push_back({x, z, park.lot.x0, park.lot.z0, park.lot.x1, park.lot.z1, static_cast<std::int64_t>(park.stream)});
            }
        }
    }
    return all;
}

}  // namespace

// REQ-168
TEST(ParkPlan, ParksStandOnFreeLand) {
    const sim::City city = SmallCity();
    ParkPlan plan;
    EXPECT_FALSE(plan.Update(city).empty());
    const sim::LandMap land = sim::LandOf(city);
    const auto parks = All(plan);
    ASSERT_FALSE(parks.empty());
    std::set<std::int64_t> streams;
    for (const auto& park : parks) {
        EXPECT_TRUE(land.Fits({static_cast<std::int32_t>(park[2]), static_cast<std::int32_t>(park[3]), static_cast<std::int32_t>(park[4]),
                               static_cast<std::int32_t>(park[5])}));
        EXPECT_TRUE(streams.insert(park[6]).second);
    }
}

TEST(ParkPlan, NothingChangesWhileTheLotsStay) {
    sim::City city = SmallCity();
    ParkPlan plan;
    (void)plan.Update(city);
    EXPECT_TRUE(plan.Update(city).empty());
    city.buildings.front().floors += 1;
    EXPECT_TRUE(plan.Update(city).empty());
}

TEST(ParkPlan, AChangeGivesTheParksOfAFreshPlan) {
    const sim::City city = SmallCity();
    ParkPlan plan;
    (void)plan.Update(city);
    const auto whole = All(plan);
    bool changedAny = false;
    for (std::size_t gone = 0; gone < city.buildings.size(); gone += 7) {
        sim::City less = city;
        less.buildings.erase(less.buildings.begin() + static_cast<std::ptrdiff_t>(gone));
        const auto squares = plan.Update(less);
        changedAny = changedAny || !squares.empty();
        EXPECT_LE(squares.size(), 4U);
        ParkPlan fresh;
        (void)fresh.Update(less);
        EXPECT_EQ(All(plan), All(fresh)) << "without building " << gone;
        // And back.
        EXPECT_EQ(plan.Update(city), squares);
        EXPECT_EQ(All(plan), whole);
    }
    EXPECT_TRUE(changedAny);
}
