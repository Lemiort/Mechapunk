// REQ-347: the shopping bag in a robot's hand.
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include <glm/geometric.hpp>

#include "Mesh.hpp"
#include "RobotHand.hpp"

using namespace mechapunk;

TEST(RobotHand, AWayIsFollowedBetweenItsSteps) {
    const std::vector<glm::vec3> way{{0.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 1.0F}, {0.0F, 1.0F, 0.0F}};
    EXPECT_FLOAT_EQ(OnJointWay(way, 0.0F, 2.0F).z, 0.0F);
    EXPECT_FLOAT_EQ(OnJointWay(way, 0.5F, 2.0F).z, 0.5F);
    EXPECT_FLOAT_EQ(OnJointWay(way, 1.0F, 2.0F).z, 1.0F);
    EXPECT_FLOAT_EQ(OnJointWay(way, 9.0F, 2.0F).z, 0.0F) << "past its end it stays there";
    EXPECT_EQ(OnJointWay({}, 1.0F, 2.0F), glm::vec3(0.0F));
}

TEST(RobotHand, WhoSitsHasTheBagOnTheFloorBesideIt) {
    const glm::vec3 place = BagPlace(RobotAct::Sitting, {-0.3F, 0.7F, 0.3F});
    EXPECT_LT(place.x, -0.35F);
    EXPECT_LT(place.z + RobotClipShift(RobotAct::Sitting), 0.3F) << "not in the counter before it";
    EXPECT_FLOAT_EQ(place.y, 0.0F);
    EXPECT_FLOAT_EQ(BagPlace(RobotAct::Sitting, {}, 0.3F).y, -0.3F) << "on the floor, not at a stool's height";
}

TEST(RobotHand, TheShippedRobotsFistHangsAtItsRightSide) {
    const SkinnedModelData data = LoadSkinnedModelData((std::filesystem::path{MECHAPUNK_ROBOT_DIR} / "clips.glb").string());
    for (const RobotAct act : {RobotAct::Standing, RobotAct::Walking}) {
        const std::string name{RobotClipName(act)};
        const auto clip = std::ranges::find(data.animations.clips, name, &AnimationClip::name);
        ASSERT_NE(clip, data.animations.clips.end()) << name;
        const std::vector<glm::vec3> way = JointWay(data.animations.skeleton, *clip, kRobotFist);
        ASSERT_GT(way.size(), 1U) << name;
        for (const glm::vec3& fist : way) {
            EXPECT_LT(fist.x, -0.1F) << name;
            EXPECT_GT(fist.x, -0.7F) << name;
            EXPECT_GT(BagPlace(act, fist).y, 0.0F) << name << ": the bag touches the floor";
            EXPECT_LT(fist.y, 1.2F) << name;
        }
        EXPECT_TRUE(JointWay(data.animations.skeleton, *clip, "no such joint").empty());
    }
}
