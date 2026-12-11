// The wage tests of the careers task, split off `CareersTests.cpp` to make
// room in its module (task S7, step S7a): `WageAtLevel`, the promotion
// ladder and the job titles are what these two read, and the module stood
// at its 25000-token limit once the demolition machinery joined
// `Construction.hpp`. The promotions, firings, evictions and sites tests
// stay in `CareersTests.cpp`; these two share no helper with them, so each
// file stands alone the way `ConstructionWorkplacesTests.cpp` does.

#include <gtest/gtest.h>

#include <cstdint>
#include <string>

#include "mechapunk/sim/Careers.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

TEST(Careers, LevelsPayMoreAndTakeLongerToClimb) {
    EXPECT_EQ(sim::WageAtLevel(100, 0), 100U);
    EXPECT_EQ(sim::WageAtLevel(100, 1), 115U);
    EXPECT_EQ(sim::WageAtLevel(100, 3), 145U);
    EXPECT_LT(sim::PromotionTarget(0), sim::PromotionTarget(1));
    EXPECT_EQ(sim::JobTitle(0), "junior");
    EXPECT_EQ(sim::JobTitle(sim::kMaxJobLevel), "lead");
}

TEST(Careers, WagesFollowTheJobLevel) {
    sim::World world = sim::World::Generate({.seed = 3, .robots = 120});
    std::uint64_t shifts = 0;
    world.SetEventSink([&](const sim::SimEvent& event) {
        if (event.kind != sim::EventKind::ShiftEnded) {
            return;
        }
        const sim::Robot* robot = world.FindRobot(event.robot);
        const auto room = world.Rooms().Find(event.room);
        ASSERT_TRUE(robot != nullptr && room.has_value());
        // The level's wage, at the share of it the employer pays now.
        const sim::Organization* employer = world.FindOrganization(room->room->owner);
        ASSERT_NE(employer, nullptr);
        // The level's wage at the employer's share of it, less the wage tax.
        const std::int64_t wage =
            static_cast<std::int64_t>(
                sim::WageAtLevel(sim::JobShift(*room, robot->id).wage, robot->jobLevel)) *
            employer->payPercent / 100;
        EXPECT_EQ(event.credits, wage - (wage * static_cast<std::int64_t>(sim::SimSettings{}.economy.wageTaxPercent) / 100));
        ++shifts;
    });
    world.RunFor(3 * sim::kMinutesPerDay);
    EXPECT_GT(shifts, 200U);
}
