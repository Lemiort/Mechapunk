// Where robots go in their time off (Outings.cpp): the venues that cannot win
// are passed over, and that never changes where a robot goes.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Robot.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {
// Robots of every sort: tired, worn, broken, rich, poor and in company.
void MakeThemDiffer(sim::WorldState& state) {
    for (std::size_t i = 0; i != state.robots.size(); ++i) {
        sim::Robot& robot = state.robots[i];
        const auto need = [&](std::size_t step) { return static_cast<std::int32_t>((i * step) % 1000); };
        robot.needs = {.charge = need(7), .condition = need(13), .social = need(29), .fun = need(53)};
        robot.credits = static_cast<std::int64_t>((i * 31) % 700);
        robot.savings = static_cast<std::int64_t>((i % 3) * 900);
        robot.wear = static_cast<std::int32_t>((i * 41) % 1000);
        // Friends and rivals, some of them out now.
        robot.bonds.clear();
        for (const std::size_t step : {1U, 2U, 3U}) {
            robot.bonds.push_back({.robot = state.robots[(i + (step * 97)) % state.robots.size()].id,
                                   .level = step == 1   ? sim::BondLevel::Friend
                                            : step == 2 ? sim::BondLevel::CloseFriend
                                                        : sim::BondLevel::Rival});
        }
        if (i % 11 == 0) {
            sim::Part(robot.body, sim::BodyPart::Legs).condition = static_cast<std::int32_t>((i * 37) % 1000);
        }
        if (i % 17 == 0) {
            sim::Part(robot.body, sim::BodyPart::LeftHand) = {.condition = 0, .lost = true};
        }
        if (i % 23 == 0) {
            sim::Part(robot.body, sim::BodyPart::Legs) = {.condition = 0, .lost = true};
        }
    }
}
}  // namespace

// REQ-337
TEST(Outings, PassingOverHopelessVenuesChangesNoChoice) {
    sim::World world = sim::World::Generate({.seed = 6, .robots = 3000});
    ASSERT_FALSE(world.State().city.stations.empty());  // Some go by metro.
    world.RunFor(sim::kMinutesPerDay);
    std::set<std::uint64_t> chosen;
    std::uint32_t home = 0;
    std::uint32_t wet = 0;
    for (int look = 0; look != 24; ++look) {
        // Far from the usual numbers, too, in turn.
        sim::SimSettings settings;
        settings.behaviour.walkCostPerMinute = look % 3 == 1 ? 0 : 6;
        settings.behaviour.maxWhim = look % 4 == 1 ? 0 : 80;
        settings.behaviour.priceCostPerCredit = look % 5 == 1 ? 40 : 3;
        settings.square.musicFunPercent = look % 2 == 1 ? 200 : settings.square.musicFunPercent;
        world.SetSettings(settings);
        world.RunFor((3 * sim::kMinutesPerHour) + 7);
        wet += world.State().weather.rain > 0 ? 1 : 0;
        sim::WorldState state = world.State();
        MakeThemDiffer(state);
        // Only asked, never run: such robots need not be a city's.
        std::vector<sim::EntityId> some;
        for (const sim::RoomRef& bar : world.Rooms().RoomsOfKind(sim::RoomKind::Bar)) {
            some.push_back(bar.room->id);
        }
        std::ranges::sort(some);
        for (std::size_t i = 0; i != state.robots.size(); ++i) {
            const sim::Robot& robot = state.robots[i];
            const std::vector<sim::EntityId> within = i % 5 == 0 ? some : std::vector<sim::EntityId>{};
            const auto whims = static_cast<std::uint32_t>(i * 2654435761U);
            const sim::EntityId quick = world.ChooseOuting(robot, within, whims);
            ASSERT_EQ(quick.value, world.ChooseOuting(robot, within, whims, true).value)
                << "robot " << robot.id.value << " at minute " << world.CurrentTick();
            chosen.insert(quick.value);
            home += quick == robot.apartment ? 1 : 0;
        }
    }
    EXPECT_GT(chosen.size(), 50U);
    EXPECT_GT(home, 100U);
    EXPECT_GT(wet, 0U);  // The square in rain and in dry weather.
    EXPECT_LT(wet, 24U);
}
