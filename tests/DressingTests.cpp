// REQ-279: every robot has its body parts and one suit on it, as items of the
// city; newcomers get theirs, a scrapped robot's go with it.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/Wardrobe.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

std::map<std::uint64_t, std::vector<sim::Item>> Worn(
    const sim::WorldState& state) {
    std::map<std::uint64_t, std::vector<sim::Item>> worn;
    for (const sim::Item& item : state.items) {
        if (item.place == sim::ItemPlace::Worn) {
            worn[item.where.value].push_back(item);
        }
    }
    return worn;
}

// The robot's items are exactly those of the look drawn for it.
void ExpectDressed(const sim::WorldState& state, sim::EntityId robot) {
    const auto worn = Worn(state);
    const auto found = worn.find(robot.value);
    ASSERT_NE(found, worn.end()) << robot.value;
    const sim::Look look = sim::ChooseLook(state.seed, robot.value);
    const std::size_t head = look.hasHair ? 4 : 3;
    constexpr std::size_t kBodySlots = 5;
    ASSERT_EQ(found->second.size(),
              head + kBodySlots + look.outfit->suit->garments.size())
        << robot.value;
    std::vector<std::string_view> designs;
    for (const sim::Item& item : found->second) {
        EXPECT_EQ(item.owner, robot);
        EXPECT_EQ(item.count, 1U);
        EXPECT_EQ(item.condition, 1000);
        EXPECT_EQ(item.material, item.kind == sim::ItemKind::Garment
                                     ? sim::Material::Fabric
                                     : sim::Material::Steel);
        designs.push_back(item.design);
    }
    const auto outfit = sim::FindOutfit(designs);
    ASSERT_TRUE(outfit.has_value()) << robot.value;
    EXPECT_EQ(outfit->suit, look.outfit->suit);
    EXPECT_EQ(outfit->style, look.outfit->style);
}

bool SortedById(const std::vector<sim::Item>& items) {
    return std::ranges::is_sorted(items, {}, &sim::Item::id);
}

}  // namespace

TEST(Dressing, EveryRobotOfANewCityWearsItsLook) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 200});
    for (const sim::Robot& robot : world.State().robots) {
        ExpectDressed(world.State(), robot.id);
        // Worn things are not carried.
        EXPECT_TRUE(robot.held.empty()) << robot.name;
    }
    EXPECT_EQ(Worn(world.State()).size(), world.State().robots.size());
    EXPECT_TRUE(SortedById(world.State().items));
}

TEST(Dressing, AScrappedRobotLeavesNothingAndANewcomerIsDressed) {
    sim::World start = sim::World::Generate({.seed = 7, .robots = 150});
    start.RunFor(sim::kMinutesPerDay + (23 * 60));  // Day 2, 23:00.
    sim::WorldState state = start.State();
    sim::Robot& doomed = state.robots[10];
    doomed.wear = sim::kMaxWear - 1;
    sim::CapBody(doomed);
    const sim::EntityId doomedId = doomed.id;
    const std::uint64_t lastId = state.robots.back().id.value;

    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    world->RunFor(10 * 60);  // Past midnight and the first train.

    ASSERT_EQ(world->FindRobot(doomedId), nullptr);
    EXPECT_FALSE(Worn(world->State()).contains(doomedId.value));
    const sim::Robot& newcomer = world->State().robots.back();
    ASSERT_GT(newcomer.id.value, lastId);
    ExpectDressed(world->State(), newcomer.id);
    EXPECT_TRUE(SortedById(world->State().items));
    EXPECT_TRUE(sim::ValidateWorldState(world->State()));
}

TEST(Dressing, WhatRobotsWearSurvivesASaveAndALoad) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 10000});
    const auto json = sim::SerializeWorld(world.State());
    ASSERT_TRUE(json.has_value()) << json.error();
    const auto state = sim::DeserializeWorld(*json);
    ASSERT_TRUE(state.has_value()) << state.error();
    EXPECT_EQ(state->items, world.State().items);
}
