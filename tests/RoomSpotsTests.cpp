// REQ-311
// Who takes which spot in the rooms being shown (RoomSpots.hpp).

#include <gtest/gtest.h>

#include <cstdint>
#include <set>
#include <vector>

#include "RoomSpots.hpp"

using namespace mechapunk;

namespace {

constexpr sim::EntityId kSquareRoom{1};
constexpr sim::EntityId kBar{2};

RoomPlan Room(sim::EntityId id, std::size_t spots) {
    RoomPlan plan;
    plan.room = id;
    plan.spots.resize(spots);
    return plan;
}

RobotFrame Inside(std::uint64_t id, sim::EntityId room) {
    RobotFrame robot;
    robot.id = sim::EntityId{id};
    robot.activity = sim::RobotActivity::Visiting;
    robot.location = room;
    return robot;
}

RobotFrame Walking(std::uint64_t id, sim::EntityId from, sim::EntityId to) {
    RobotFrame robot = Inside(id, from);
    robot.activity = sim::RobotActivity::Walking;
    robot.destination = to;
    return robot;
}

}  // namespace

// A robot on its way between two shown rooms sets off from the spot it had and
// ends at the spot it is given, whichever way it goes.
TEST(RoomSpots, ARobotKeepsBothEndsOfItsWalk) {
    const RoomPlan square = Room(kSquareRoom, 120);
    const RoomPlan bar = Room(kBar, 7);
    const std::vector<const RoomPlan*> rooms{&bar, &square};
    for (const auto& [from, to] : {std::pair{kSquareRoom, kBar}, std::pair{kBar, kSquareRoom}}) {
        for (std::uint64_t id = 100; id < 140; ++id) {
            // Others there make its spot another than its favourite one.
            std::vector<RobotFrame> robots;
            for (std::uint64_t other = 1; other <= 4; ++other) {
                robots.push_back(Inside(other, from));
            }
            robots.push_back(Inside(id, from));
            RoomSpots spots = AssignRoomSpots(robots, rooms, kSquareRoom, {});
            const auto had = spots.Find(id, from);
            ASSERT_TRUE(had);
            robots.back() = Walking(id, from, to);
            spots = AssignRoomSpots(robots, rooms, kSquareRoom, spots);
            const auto goes = spots.Find(id, to);
            ASSERT_TRUE(goes);
            // Frame after frame, though its old spot is taken again.
            robots.push_back(Inside(500, from));
            for (int frame = 0; frame < 3; ++frame) {
                spots = AssignRoomSpots(robots, rooms, kSquareRoom, spots);
                EXPECT_EQ(spots.Find(id, from), had) << id;
                EXPECT_EQ(spots.Find(id, to), goes) << id;
            }
            robots[4] = Inside(id, to);
            spots = AssignRoomSpots(robots, rooms, kSquareRoom, spots);
            EXPECT_EQ(spots.Find(id, to), goes) << id;
            EXPECT_FALSE(spots.Find(id, from)) << id;
        }
    }
}

TEST(RoomSpots, NobodySharesASpotWhileOneIsFree) {
    const RoomPlan square = Room(kSquareRoom, 120);
    std::vector<RobotFrame> robots;
    for (std::uint64_t id = 1; id <= 120; ++id) {
        robots.push_back(Inside(id * 7, kSquareRoom));
    }
    const RoomSpots spots = AssignRoomSpots(robots, {&square}, kSquareRoom, {});
    std::set<std::size_t> taken;
    for (const RobotFrame& robot : robots) {
        taken.insert(spots.Find(robot.id.value, kSquareRoom).value());
    }
    EXPECT_EQ(taken.size(), 120U);
}
