// What a click or a link selects (Selection.hpp): the organization's page keeps
// the open building, and a robot, a room or a building closes that page.

#include <gtest/gtest.h>

#include <utility>

#include "Selection.hpp"
#include "WalkPoint.hpp"

using mechapunk::AfterClick;
using mechapunk::AfterRequest;
using mechapunk::FloorBetween;
using mechapunk::FollowedFloor;
using mechapunk::SelectedCar;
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

// REQ-340
TEST(Selection, TheFloorOfAFollowedRobotIsOpenAllTheWay) {
    FollowedFloor follow;
    Selection now{.robot = kRobot};
    // In at the door, up two floors and into its room, where it stays.
    for (const auto& [floor, tick] : {std::pair{0U, 10.0}, {1U, 10.2}, {2U, 10.4}, {2U, 11.0}}) {
        now = follow.After(now, {.building = kBuilding, .floor = floor}, tick);
        EXPECT_EQ(now.building, kBuilding);
        EXPECT_EQ(now.floor, floor);
        EXPECT_EQ(now.robot, kRobot);
    }
    // Out, and into the next building.
    now = follow.After(now, {}, 20.0);
    EXPECT_FALSE(now.building.IsValid());
    EXPECT_EQ(now.robot, kRobot);
    EXPECT_EQ(follow.After(now, {.building = kOther, .floor = 0}, 20.01).building, kOther);
}

// REQ-340
TEST(Selection, ABuildingDoesNotFlickerAtItsDoor) {
    FollowedFloor follow;
    Selection now = follow.After({.robot = kRobot}, {.building = kBuilding}, 10.0);
    // Its furniture puts the robot back outside for a moment.
    now = follow.After(now, {}, 10.0);
    EXPECT_EQ(now.building, kBuilding);
    now = follow.After(now, {}, 10.0 + FollowedFloor::kHoldMinutes);
    EXPECT_FALSE(now.building.IsValid());
    // Whoever goes in is seen at once.
    now = follow.After(now, {.building = kBuilding}, 10.0 + FollowedFloor::kHoldMinutes);
    EXPECT_EQ(now.building, kBuilding);
}

// REQ-340
TEST(Selection, ALiftPassesEveryFloor) {
    EXPECT_EQ(FloorBetween(0, 8, 0.0F), 0U);
    EXPECT_EQ(FloorBetween(0, 8, 0.5F), 4U);
    EXPECT_EQ(FloorBetween(0, 8, 1.0F), 8U);
    EXPECT_EQ(FloorBetween(8, 2, 0.0F), 8U);
    EXPECT_EQ(FloorBetween(8, 2, 1.0F), 2U);
    // A flight of stairs belongs to the floor it goes up from.
    EXPECT_EQ(FloorBetween(3, 4, 0.9F), 3U);
    EXPECT_EQ(FloorBetween(4, 3, 0.1F), 3U);
}

// REQ-342
TEST(Selection, ACarOfATrainGivesWayToWhateverIsSelectedNext) {
    const mechapunk::TrainCar car{.line = 1, .train = 2, .car = 1};
    const Selection selected = mechapunk::SelectionOf(car);
    EXPECT_EQ(SelectedCar(selected), car);
    EXPECT_FALSE(SelectedCar({.line = 1})) << "a line alone is the line's page";
    for (const Selection& next :
         {AfterClick(selected, {.robot = kRobot}), AfterRequest(selected, {.organization = kFirm}, 0),
          AfterRequest(selected, {.robot = kRobot}, 0), AfterRequest(selected, {.building = kBuilding}, 3),
          AfterRequest(selected, {.station = 4}, 0)}) {
        EXPECT_FALSE(SelectedCar(next));
        EXPECT_EQ(next.line, UINT32_MAX);
    }
    const Selection inside{.building = kBuilding, .floor = 1, .robot = kRobot};
    EXPECT_EQ(SelectedCar(AfterRequest(inside, selected, 0)), car);
    EXPECT_FALSE(AfterRequest(inside, selected, 0).robot.IsValid());
}

// REQ-344
TEST(Selection, TheStationStaysOpenRoundItsTrain) {
    const mechapunk::TrainCar car{.line = mechapunk::kIntercityLine, .train = 2, .car = 3};
    const Selection hall{.building = kBuilding, .floor = 0, .room = kRoom};
    const Selection chosen = AfterClick(hall, {.building = kBuilding, .car = car});
    EXPECT_EQ(chosen.building, kBuilding);
    EXPECT_FALSE(chosen.room.IsValid());
    EXPECT_EQ(SelectedCar(chosen), car);
    // Out on the line, or from another building, nothing stays open.
    EXPECT_FALSE(AfterClick(hall, {.car = car}).building.IsValid());
    EXPECT_FALSE(AfterClick({.building = kOther}, {.building = kBuilding, .car = car}).building.IsValid());
    // A link to it, with the station open and from elsewhere.
    Selection asked = mechapunk::SelectionOf(car);
    asked.building = kBuilding;
    for (const Selection& now : {hall, Selection{.building = kOther, .floor = 4}, Selection{.robot = kRobot}}) {
        const Selection next = AfterRequest(now, asked, 0);
        EXPECT_EQ(SelectedCar(next), car);
        EXPECT_EQ(next.building, kBuilding);
        EXPECT_FALSE(next.robot.IsValid());
    }
    // A robot chosen in the hall lets the train go.
    EXPECT_FALSE(SelectedCar(AfterClick(chosen, {.robot = kRobot})));
    EXPECT_FALSE(SelectedCar(AfterRequest(chosen, {.building = kBuilding, .room = kRoom}, 0)));
}

// REQ-344
TEST(Selection, TheStationOpensAsTheLockedCarComesIn) {
    const mechapunk::TrainCar car{.line = mechapunk::kIntercityLine, .train = 1, .car = 2};
    FollowedFloor follow;
    Selection now = follow.After(mechapunk::SelectionOf(car), {}, 10.0);
    EXPECT_FALSE(now.building.IsValid());
    now = follow.After(now, {.building = kBuilding}, 11.0);
    EXPECT_EQ(now.building, kBuilding);
    EXPECT_EQ(SelectedCar(now), car);
    now = follow.After(now, {}, 30.0);
    EXPECT_FALSE(now.building.IsValid());
    EXPECT_EQ(SelectedCar(now), car);
}

// REQ-345
TEST(Selection, TheCameraLocksOnWhatMoves) {
    using mechapunk::CanLockOn;
    EXPECT_TRUE(CanLockOn({.robot = kRobot}));
    EXPECT_TRUE(CanLockOn(mechapunk::SelectionOf(mechapunk::TrainCar{.line = 1})));
    EXPECT_TRUE(CanLockOn(mechapunk::SelectionOf(mechapunk::TrainCar{.line = mechapunk::kIntercityLine})));
    for (const Selection& still : {Selection{}, Selection{.building = kBuilding, .room = kRoom},
                                   Selection{.line = 1}, Selection{.station = 2}, Selection{.organization = kFirm}}) {
        EXPECT_FALSE(CanLockOn(still));
    }
}
