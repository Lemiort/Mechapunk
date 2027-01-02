// Robots out of reach of the eye are placed every few pictures and carried on in
// between.
// REQ-363
#include <gtest/gtest.h>

#include <cstdint>

#include "RobotPace.hpp"

namespace sim = mechapunk::sim;
using mechapunk::RobotPace;
using mechapunk::RobotPlacement;
using mechapunk::TrainPose;

namespace {

const sim::EntityId kRobot{7};
constexpr double kPicture = 1.0 / 60.0;

RobotPlacement At(float x) {
    return {.position = {x, 0.0F, 0.0F}, .direction = {1.0F, 0.0F, 0.0F}, .building = {}, .speed = 60.0F};
}

}  // namespace

TEST(RobotPace, ARobotIsCarriedOnTheWayItWasGoing) {
    RobotPace pace;
    pace.NewPicture(100.0, {}, 0);
    const RobotPlacement first = At(0.0F);
    pace.Note(kRobot, &first);
    pace.NewPicture(100.0 + kPicture, {}, 0);
    const RobotPace::Seen* seen = pace.Recall(kRobot);
    ASSERT_NE(seen, nullptr);
    EXPECT_NEAR(pace.Carried(*seen).position.x, 1.0F, 1e-3F);  // 60 a minute.
}

TEST(RobotPace, EachRobotIsPlacedAgainWithinAFewPictures) {
    RobotPace pace;
    double tick = 100.0;
    pace.NewPicture(tick, {}, 0);
    for (std::uint64_t id = 1; id <= 9; ++id) {
        int waited = 0;
        do {
            tick += kPicture;
            pace.NewPicture(tick, {}, 0);
            ++waited;
        } while (!pace.Due(sim::EntityId{id}));
        EXPECT_LE(waited, static_cast<int>(RobotPace::kPictures));
    }
}

TEST(RobotPace, NothingIsCarriedFarOrBackInTimeOrIntoAnotherView) {
    RobotPace pace;
    const RobotPlacement first = At(0.0F);
    pace.NewPicture(100.0, {}, 0);
    pace.Note(kRobot, &first);
    pace.NewPicture(100.0 + (2.0 * RobotPace::kCarried), {}, 0);  // The city runs fast.
    EXPECT_EQ(pace.Recall(kRobot), nullptr);
    EXPECT_TRUE(pace.Due(kRobot));
    pace.Note(kRobot, &first);
    pace.NewPicture(50.0, {}, 0);  // Another save.
    EXPECT_EQ(pace.Recall(kRobot), nullptr);
    pace.Note(kRobot, &first);
    pace.NewPicture(50.0 + kPicture, sim::EntityId{3}, 0);  // A building opened.
    EXPECT_EQ(pace.Recall(kRobot), nullptr);
}

TEST(RobotPace, OneNotSteadyOnItsWayIsNeverCarriedAndOneHiddenStaysHidden) {
    RobotPace pace;
    const RobotPlacement first = At(0.0F);
    pace.NewPicture(100.0, {}, 0);
    pace.Note(kRobot, &first);
    pace.Note(kRobot, &first, false);  // Got into a train.
    EXPECT_EQ(pace.Recall(kRobot), nullptr);
    pace.Note(kRobot, nullptr, false);
    ASSERT_NE(pace.Recall(kRobot), nullptr);
    EXPECT_TRUE(pace.Recall(kRobot)->gone);
}

TEST(RobotPace, ATrainIsPosedOnceAPicture) {
    RobotPace pace;
    int posed = 0;
    const auto pose = [&] {
        ++posed;
        return TrainPose{};
    };
    (void)pace.Train(1, 2, 100.0, pose);
    (void)pace.Train(1, 2, 100.0, pose);
    EXPECT_EQ(posed, 1);
    (void)pace.Train(1, 3, 100.0, pose);
    (void)pace.Train(1, 2, 100.0 + kPicture, pose);
    EXPECT_EQ(posed, 3);
}
