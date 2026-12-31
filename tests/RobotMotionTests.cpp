// REQ-282: the clip and time a robot plays.
#include <gtest/gtest.h>

#include <initializer_list>

#include "RobotMotion.hpp"

namespace mechapunk {
namespace {

constexpr float kStride = 1.286F;
constexpr RobotTime kWalk{
    .rounds = 2.3, .seconds = 10.0, .clipSeconds = 1.333F};

float At(RobotAct act, const RobotTime& time, std::uint64_t id = 7) {
    return RobotClipTime(act, id, time);
}

TEST(RobotMotion, AStrideOfGroundIsARoundOfTheWalk) {
    RobotTime next = kWalk;
    next.rounds += RobotWalkRounds(0.25F * kStride, kStride, 0.016F,
                                   kWalk.clipSeconds) *
                   4.0;
    next.seconds += 0.3;
    EXPECT_NEAR(At(RobotAct::Walking, kWalk), At(RobotAct::Walking, next),
                1e-3F);
    next.rounds = kWalk.rounds + 0.5;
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
    const auto rounds = [](float metres, float seconds) {
        return RobotWalkRounds(metres, kStride, seconds, kWalk.clipSeconds);
    };
    EXPECT_FLOAT_EQ(rounds(0.5F * kStride, 0.016F), 0.016F / 1.333F);
    EXPECT_FLOAT_EQ(rounds(100.3F, 0.016F), 0.016F / 1.333F);
}

// One slow picture takes a walker past a quarter of a stride and back; its legs
// go on from where they were.
TEST(RobotMotion, ASlowPictureDoesNotMakeTheLegsJump) {
    constexpr float kMetresPerSecond = 12.5F;  // x10
    double rounds = 0.0;
    for (const float seconds : {0.016F, 0.016F, 0.040F, 0.016F, 2.0F, 0.016F}) {
        const float step = RobotWalkRounds(kMetresPerSecond * seconds, kStride,
                                           seconds, kWalk.clipSeconds);
        EXPECT_GE(step, 0.0F);
        EXPECT_LE(step, 0.25F);
        RobotTime before = kWalk;
        before.rounds = rounds;
        rounds += step;
        RobotTime after = kWalk;
        after.rounds = rounds;
        // The clip moves on by the step alone, round its end.
        const float moved =
            At(RobotAct::Walking, after) - At(RobotAct::Walking, before);
        EXPECT_NEAR(moved < -1e-4F ? moved + kWalk.clipSeconds : moved,
                    step * kWalk.clipSeconds, 1e-3F);
    }
}

TEST(RobotMotion, EveryActHasItsClipAndShift) {
    EXPECT_EQ(RobotClipName(RobotAct::Walking), "Walk");
    EXPECT_EQ(RobotClipName(RobotAct::Standing), "Stand");
    EXPECT_EQ(RobotClipName(RobotAct::Sitting), "Sit");
    EXPECT_EQ(RobotClipName(RobotAct::Lying), "Lie");
    EXPECT_GT(RobotClipShift(RobotAct::Sitting), 0.0F);
    // The middle of the bed is the middle of the sleeper (REQ-332).
    EXPECT_FLOAT_EQ(RobotClipShift(RobotAct::Lying), 0.0F);
    EXPECT_EQ(RobotClipShift(RobotAct::Walking), 0.0F);
}

}  // namespace
}  // namespace mechapunk
