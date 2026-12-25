// REQ-282: the clip and time a robot plays.
#include <gtest/gtest.h>

#include <initializer_list>

#include "RobotMotion.hpp"

namespace mechapunk {
namespace {

constexpr RobotTime kWalk{.walked = 3.0,
                          .metresPerPicture = 0.02F,
                          .seconds = 10.0,
                          .clipSeconds = 1.333F,
                          .stride = 1.286F};

float At(RobotAct act, const RobotTime& time, std::uint64_t id = 7) {
    return RobotClipTime(act, id, time);
}

TEST(RobotMotion, AStrideOfGroundIsARoundOfTheWalk) {
    RobotTime next = kWalk;
    next.walked += kWalk.stride;
    next.seconds += 0.3;
    EXPECT_NEAR(At(RobotAct::Walking, kWalk), At(RobotAct::Walking, next),
                1e-3F);
    next.walked = kWalk.walked + (0.5 * kWalk.stride);
    EXPECT_GT(std::abs(At(RobotAct::Walking, kWalk) -
                       At(RobotAct::Walking, next)),
              0.5F);
}

TEST(RobotMotion, WithoutTimeOrGroundNothingMoves) {
    for (const RobotAct act : {RobotAct::Walking, RobotAct::Standing,
                               RobotAct::Sitting, RobotAct::Lying}) {
        EXPECT_EQ(At(act, kWalk), At(act, kWalk));
        EXPECT_GE(At(act, kWalk), 0.0F);
        EXPECT_LT(At(act, kWalk), kWalk.clipSeconds);
    }
    EXPECT_NE(At(RobotAct::Standing, kWalk, 7),
              At(RobotAct::Standing, kWalk, 8));
}

TEST(RobotMotion, FastWalkersKeepTheirOwnPace) {
    RobotTime fast = kWalk;
    fast.metresPerPicture = 0.5F * kWalk.stride;
    RobotTime farther = fast;
    farther.walked += 100.3;
    EXPECT_EQ(At(RobotAct::Walking, fast), At(RobotAct::Walking, farther));
}

TEST(RobotMotion, EveryActHasItsClipAndShift) {
    EXPECT_EQ(RobotClipName(RobotAct::Walking), "Walk");
    EXPECT_EQ(RobotClipName(RobotAct::Standing), "Stand");
    EXPECT_EQ(RobotClipName(RobotAct::Sitting), "Sit");
    EXPECT_EQ(RobotClipName(RobotAct::Lying), "Lie");
    EXPECT_GT(RobotClipShift(RobotAct::Sitting), 0.0F);
    EXPECT_LT(RobotClipShift(RobotAct::Lying), 0.0F);
    EXPECT_EQ(RobotClipShift(RobotAct::Walking), 0.0F);
}

}  // namespace
}  // namespace mechapunk
