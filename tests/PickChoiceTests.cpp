// REQ-292
#include <gtest/gtest.h>

#include <optional>

#include "PickChoice.hpp"

namespace mechapunk {
namespace {

constexpr float kSlack = 0.5F;

TEST(PickChoice, ARobotWinsOverTheRoomItStandsIn) {
    // The room's box begins at its ceiling, well before the robot.
    EXPECT_EQ(ChoosePick(10.0F, std::nullopt, std::nullopt, 7.0F, 11.0F, kSlack), PickKind::Robot);
}

TEST(PickChoice, ARobotBehindABuildingIsHidden) {
    EXPECT_EQ(ChoosePick(10.0F, std::nullopt, std::nullopt, std::nullopt, 5.0F, kSlack), PickKind::Building);
    EXPECT_EQ(ChoosePick(10.0F, std::nullopt, std::nullopt, 4.0F, 5.0F, kSlack), PickKind::Room);
}

TEST(PickChoice, WithoutARobotTheNearerOfRoomAndBuildingIsMeant) {
    EXPECT_EQ(ChoosePick(std::nullopt, std::nullopt, std::nullopt, 7.0F, 11.0F, kSlack), PickKind::Room);
    EXPECT_EQ(ChoosePick(std::nullopt, std::nullopt, std::nullopt, 7.0F, 5.0F, kSlack), PickKind::Building);
    EXPECT_EQ(ChoosePick(std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt, kSlack), PickKind::None);
}

// REQ-342
TEST(PickChoice, ATrainIsMeantUnlessSomethingStandsInFrontOfIt) {
    EXPECT_EQ(ChoosePick(std::nullopt, 6.0F, std::nullopt, 7.0F, 11.0F, kSlack), PickKind::Train);
    EXPECT_EQ(ChoosePick(std::nullopt, 6.0F, std::nullopt, std::nullopt, 5.0F, kSlack), PickKind::Building);
    EXPECT_EQ(ChoosePick(std::nullopt, 6.0F, std::nullopt, 4.0F, 5.0F, kSlack), PickKind::Room);
    EXPECT_EQ(ChoosePick(5.0F, 6.0F, std::nullopt, std::nullopt, std::nullopt, kSlack), PickKind::Robot) << "on the platform";
    EXPECT_EQ(ChoosePick(7.0F, 6.0F, std::nullopt, std::nullopt, std::nullopt, kSlack), PickKind::Train) << "behind the train";
}

// REQ-357
TEST(PickChoice, ABoxWinsOverItsRoomAndHidesWhatIsBehind) {
    EXPECT_EQ(ChoosePick(std::nullopt, std::nullopt, 9.0F, 7.0F, 11.0F, kSlack), PickKind::Box);
    EXPECT_EQ(ChoosePick(std::nullopt, std::nullopt, 9.0F, std::nullopt, 8.0F, kSlack), PickKind::Building);
    EXPECT_EQ(ChoosePick(10.0F, std::nullopt, 9.0F, 7.0F, 11.0F, kSlack), PickKind::Box) << "the robot stands behind the shelf";
    EXPECT_EQ(ChoosePick(8.0F, std::nullopt, 9.0F, 7.0F, 11.0F, kSlack), PickKind::Robot);
    EXPECT_EQ(ChoosePick(std::nullopt, 8.0F, 9.0F, std::nullopt, std::nullopt, kSlack), PickKind::Train);
}

}  // namespace
}  // namespace mechapunk
