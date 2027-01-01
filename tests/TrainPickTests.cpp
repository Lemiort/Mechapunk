// REQ-342
// A metro car as a click meets it, and the number that stays with it.

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include <glm/ext/vector_double2.hpp>
#include <glm/geometric.hpp>

#include "TrainPick.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;
using mechapunk::AheadCar;
using mechapunk::EntryOfCar;
using mechapunk::InsideCar;
using mechapunk::PosedIndex;
using mechapunk::PropFrame;

namespace {

constexpr float kUnit = 0.05F;

}  // namespace

// Whichever way the car faces and climbs, a ray at its side meets it from its
// nose to its tail and nowhere beyond.
TEST(TrainPick, ARayMeetsTheCarOnItsOwnAxes) {
    for (const float degrees : {0.0F, 37.0F, 90.0F, 200.0F}) {
        for (const float climb : {0.0F, 0.1F, -0.1F}) {
            const float turn = glm::radians(degrees);
            const PropFrame car{.origin = {3.0F, 0.5F, -2.0F},
                                .forward = glm::normalize(glm::vec3{std::sin(turn), climb, std::cos(turn)})};
            const auto entry = [&](float along, float up) {
                const glm::vec3 from = car.At({10.0F, up, along}, kUnit);
                return EntryOfCar({.origin = from, .direction = -car.Side()}, car, kUnit);
            };
            for (const float along : {-6.4F, 0.0F, 6.4F}) {
                ASSERT_TRUE(entry(along, 2.0F)) << degrees << " " << along;
                EXPECT_NEAR(*entry(along, 2.0F), (10.0F - 1.45F) * kUnit, 1e-4F);
            }
            EXPECT_FALSE(entry(6.7F, 2.0F));
            EXPECT_FALSE(entry(-6.7F, 2.0F));
            EXPECT_FALSE(entry(0.0F, 4.2F));
            EXPECT_TRUE(InsideCar(car.At({1.0F, 2.0F, 5.0F}, kUnit), car, kUnit));
            EXPECT_FALSE(InsideCar(car.At({1.6F, 2.0F, 5.0F}, kUnit), car, kUnit));
        }
    }
}

// The way a train faces on a track, in meters along x and z.
glm::dvec2 HeadingOf(const sim::City& city, const std::vector<sim::TrackMove>& way, const sim::TrainState& train,
                     bool closed) {
    const auto at = [&](double offset) {
        const auto pose = sim::PoseOnCycle(city.guideway, way, train.move, train.alongMm, offset, closed);
        return glm::dvec2{pose.x, pose.z};
    };
    return at(500.0) - at(-500.0);
}

// Over a day every train starts out with car 0 ahead, and another car comes
// ahead only as the train turns round or is driven the other way from its
// depot's track than along its line.
TEST(TrainPick, TheCarAheadChangesOnlyWhenTheTrainIsDrivenTheOtherWay) {
    using Phase = sim::TrainState::Phase;
    std::array<int, 2> comesOut{};  // Ahead, and backward.
    int turns = 0;
    for (const std::uint64_t seed : {1U, 3U, 6U, 11U}) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 1000});
        const sim::City& city = world.State().city;
        const sim::Metro metro(city);
        for (std::uint32_t line = 0; line < metro.Lines().size(); ++line) {
            const sim::TransitLine& saved = city.lines.at(line);
            if (saved.fromDepot.empty()) {
                continue;
            }
            sim::TrainState before = metro.TrainAt(line, 0, 0.0);
            for (double time = 0.05; time < 1440.0; time += 0.05) {
                const sim::TrainState now = metro.TrainAt(line, 0, time);
                const bool changed = AheadCar(city, now) != AheadCar(city, before);
                if (now.phase == Phase::LeavingDepot) {
                    EXPECT_EQ(AheadCar(city, now), 0U);
                }
                if (before.phase == Phase::LeavingDepot && now.phase == Phase::Running) {
                    const bool same = glm::dot(HeadingOf(city, saved.fromDepot.front(), before, false),
                                               HeadingOf(city, saved.cycle, now, true)) > 0.0;
                    EXPECT_EQ(changed, !same) << "seed " << seed << " line " << line;
                    ++comesOut.at(same ? 0 : 1);
                } else if (before.phase == Phase::Running && now.phase == Phase::Running) {
                    EXPECT_EQ(changed, now.turned && !before.turned)
                        << "seed " << seed << " line " << line << " at " << time;
                    turns += changed ? 1 : 0;
                }
                before = now;
            }
        }
    }
    EXPECT_GT(comesOut[0], 0);
    EXPECT_GT(comesOut[1], 0);
    EXPECT_GT(turns, 10);
    EXPECT_EQ(PosedIndex(0, 0), 1U) << "the car ahead is posed last";
    EXPECT_EQ(PosedIndex(0, 1), 0U);
}
