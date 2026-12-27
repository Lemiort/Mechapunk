// What a click or a link selects (Selection.hpp): the organization's page keeps
// the open building, and a robot, a room or a building closes that page.

#include <gtest/gtest.h>

#include "Selection.hpp"

using mechapunk::AfterClick;
using mechapunk::AfterRequest;
using mechapunk::Selection;
using mechapunk::sim::EntityId;

namespace {

constexpr EntityId kBuilding{7};
constexpr EntityId kOther{8};
constexpr EntityId kRoom{21};
constexpr EntityId kRobot{31};
constexpr EntityId kFirm{41};

}  // namespace

// REQ-006
TEST(Selection, AnOrganizationsPageKeepsTheOpenBuilding) {
    const Selection open{.building = kBuilding, .floor = 3, .room = kRoom, .robot = kRobot,
                         .gang = EntityId{51}, .project = kBuilding};
    const Selection after = AfterRequest(open, {.organization = kFirm}, 0);
    EXPECT_EQ(after.organization, kFirm);
    EXPECT_EQ(after.building, kBuilding);
    EXPECT_EQ(after.floor, 3U);
    EXPECT_FALSE(after.robot.IsValid());
    EXPECT_FALSE(after.room.IsValid());
    EXPECT_FALSE(after.gang.IsValid());
    EXPECT_FALSE(after.project.IsValid());
}

// REQ-006
TEST(Selection, ARobotARoomOrABuildingClosesTheOrganizationsPage) {
    const Selection page{.building = kBuilding, .floor = 3, .organization = kFirm};
    // By a link: outdoors, in the open building and in another one.
    for (const Selection& next :
         {Selection{.robot = kRobot}, Selection{.building = kBuilding, .floor = 2, .robot = kRobot},
          Selection{.building = kBuilding, .floor = 2, .room = kRoom}, Selection{.building = kBuilding},
          Selection{.building = kOther, .organization = kFirm}}) {
        const Selection after = AfterRequest(page, next, 10);
        EXPECT_FALSE(after.organization.IsValid());
        EXPECT_EQ(after.building, next.building);
        EXPECT_EQ(after.floor, next.floor);
        EXPECT_EQ(after.room, next.room);
        EXPECT_EQ(after.robot, next.robot);
    }
    // By a click.
    const Selection robot = AfterClick(page, {.building = kBuilding, .robot = kRobot});
    EXPECT_EQ(robot.robot, kRobot);
    EXPECT_FALSE(robot.organization.IsValid());
    EXPECT_EQ(robot.building, kBuilding);
    const Selection room = AfterClick(robot, {.building = kBuilding, .room = kRoom});
    EXPECT_EQ(room.room, kRoom);
    EXPECT_FALSE(room.robot.IsValid());
    EXPECT_FALSE(AfterClick(page, {.building = kBuilding}).organization.IsValid());
}

TEST(Selection, ALinkStaysOnTheBuildingsFloorsAndKeepsItsGangAndProject) {
    const Selection after = AfterRequest(
        {}, {.building = kBuilding, .floor = 40, .gang = EntityId{51}, .project = kBuilding}, 6);
    EXPECT_EQ(after.floor, 5U);
    EXPECT_EQ(after.gang, EntityId{51});
    EXPECT_EQ(after.project, kBuilding);
}
