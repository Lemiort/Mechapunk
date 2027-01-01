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

// As the view does it for every picture.
RoomSpots Assign(const std::vector<RobotFrame>& robots, const std::vector<const RoomPlan*>& rooms,
                 sim::EntityId square, const RoomSpots& before) {
    return AssignRoomSpots(RobotsNear(robots, rooms, before), rooms, square, before);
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
            RoomSpots spots = Assign(robots, rooms, kSquareRoom, {});
            const auto had = spots.Find(id, from);
            ASSERT_TRUE(had);
            robots.back() = Walking(id, from, to);
            spots = Assign(robots, rooms, kSquareRoom, spots);
            const auto goes = spots.Find(id, to);
            ASSERT_TRUE(goes);
            // Frame after frame, though its old spot is taken again.
            robots.push_back(Inside(500, from));
            for (int frame = 0; frame < 3; ++frame) {
                spots = Assign(robots, rooms, kSquareRoom, spots);
                EXPECT_EQ(spots.Find(id, from), had) << id;
                EXPECT_EQ(spots.Find(id, to), goes) << id;
            }
            robots[4] = Inside(id, to);
            spots = Assign(robots, rooms, kSquareRoom, spots);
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
    const RoomSpots spots = Assign(robots, {&square}, kSquareRoom, {});
    std::set<std::size_t> taken;
    for (const RobotFrame& robot : robots) {
        taken.insert(spots.Find(robot.id.value, kSquareRoom).value());
    }
    EXPECT_EQ(taken.size(), 120U);
}

// REQ-316
TEST(RoomSpots, OnlyThoseWhoComeStayOrLeaveAreLookedAt) {
    const RoomPlan square = Room(kSquareRoom, 120);
    constexpr sim::EntityId kHome{3};
    const std::vector<RobotFrame> robots{Inside(1, kHome), Inside(2, kSquareRoom), Walking(3, kHome, kSquareRoom),
                                         Walking(4, kSquareRoom, kHome), Walking(5, kHome, kBar),
                                         Walking(6, kBar, kHome)};
    const auto ids = [&](const RoomSpots& before) {
        std::vector<std::uint64_t> found;
        for (const RobotFrame* robot : RobotsNear(robots, {&square}, before)) {
            found.push_back(robot->id.value);
        }
        return found;
    };
    EXPECT_EQ(ids({}), (std::vector<std::uint64_t>{2, 3, 4}));
    // The bar was shown a moment ago: who walks out of it keeps its spot there.
    RoomSpots before;
    before.taken[6] = {.room = kBar, .spot = 4};
    EXPECT_EQ(ids(before), (std::vector<std::uint64_t>{2, 3, 4, 5, 6}));
    EXPECT_EQ(Assign(robots, {&square}, kSquareRoom, before).Find(6, kBar), 4U);
}


// REQ-358
TEST(RoomSpots, MoreStaffThanTheCounterHoldsStandOnTheFloor) {
    RoomPlan shop = Room(kBar, 12);
    shop.staffSpots = 1;
    shop.sought = 4;
    std::vector<RobotFrame> robots;
    for (std::uint64_t id = 1; id <= 12; ++id) {
        robots.push_back(Inside(id * 7, kBar));
        if (id > 7) {
            robots.back().workspace = kBar;
        }
    }
    // Four of the staff first: nobody in a guest's place at a shelf.
    std::vector<RobotFrame> staff(robots.begin() + 8, robots.end());
    RoomSpots spots = Assign(staff, {&shop}, kSquareRoom, {});
    std::set<std::size_t> taken;
    for (const RobotFrame& robot : staff) {
        taken.insert(spots.Find(robot.id.value, kBar).value());
    }
    EXPECT_EQ(taken.size(), 4U);
    EXPECT_GE(*taken.begin(), 4U);
    EXPECT_TRUE(taken.contains(11U)) << "one is behind the counter";
    // Then all: as many as there are places, and who had one keeps it.
    const RoomSpots all = Assign(robots, {&shop}, kSquareRoom, spots);
    taken.clear();
    for (const RobotFrame& robot : robots) {
        taken.insert(all.Find(robot.id.value, kBar).value());
    }
    EXPECT_EQ(taken.size(), 12U);
    for (const RobotFrame& robot : staff) {
        EXPECT_EQ(all.Find(robot.id.value, kBar), spots.Find(robot.id.value, kBar));
    }
}

// REQ-358
TEST(RoomSpots, CouriersLeaveTheWorkersTheirPlaces) {
    RoomPlan hall = Room(kBar, 10);
    hall.sought = 4;
    hall.workplace = true;
    std::vector<RobotFrame> robots;
    for (std::uint64_t id = 1; id <= 3; ++id) {
        robots.push_back(Inside(id * 7, kBar));
    }
    const RoomSpots couriers = Assign(robots, {&hall}, kSquareRoom, {});
    for (std::uint64_t id = 4; id <= 7; ++id) {
        robots.push_back(Inside(id * 7, kBar));
        robots.back().workspace = kBar;
    }
    const RoomSpots spots = Assign(robots, {&hall}, kSquareRoom, couriers);
    std::set<std::size_t> taken;
    for (std::size_t at = 0; at < robots.size(); ++at) {
        const std::size_t spot = spots.Find(robots[at].id.value, kBar).value();
        EXPECT_EQ(spot < 4, at >= 3);
        taken.insert(spot);
    }
    EXPECT_EQ(taken.size(), 7U);
}

// REQ-347
TEST(RoomSpots, GuestsTakeTheSoughtSpotsFirst) {
    RoomPlan shop = Room(kBar, 20);
    shop.staffSpots = 2;
    shop.sought = 5;
    std::vector<RobotFrame> robots;
    for (std::uint64_t id = 1; id <= 8; ++id) {
        robots.push_back(Inside(id * 7, kBar));
    }
    robots.push_back(Inside(1000, kBar));
    robots.back().workspace = kBar;
    const RoomSpots spots = Assign(robots, {&shop}, kSquareRoom, {});
    std::set<std::size_t> taken;
    for (std::size_t at = 0; at < 8; ++at) {
        taken.insert(spots.Find(robots[at].id.value, kBar).value());
    }
    ASSERT_EQ(taken.size(), 8U);
    EXPECT_EQ(*std::next(taken.begin(), 4), 4U) << "all five are taken";
    EXPECT_LT(*taken.rbegin(), 18U) << "behind the counter stand the staff";
    EXPECT_GE(spots.Find(1000, kBar).value(), 18U);
}
