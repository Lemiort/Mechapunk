// How many newcomers a growing town takes in a night: as many as it has free
// dorm beds, jobs its own jobless leave, and seats on the day's trains.
// REQ-318
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "Openings.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Newcomers.hpp"
#include "mechapunk/sim/Settings.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace {

namespace sim = mechapunk::sim;

constexpr std::int64_t kSeatsPerTrain = 114;

sim::NewcomerRoom RoomIn(const sim::WorldState& state) {
    return sim::RoomForNewcomers(state, sim::RoomIndex(state.city));
}

sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << world.error();
    return std::move(*world);
}

// A city with many free beds and jobs, a minute before midnight, whose rules
// let newcomers in.
sim::WorldState Roomy() {
    sim::World world = sim::World::Generate({.seed = 5, .robots = 400});
    world.RunFor(sim::kMinutesPerDay - 1);
    sim::WorldState state = world.State();
    state.settings.population.immigration = 1;
    return state;
}

// The places open, found by giving out one job after another as the city does,
// until no shift has any left.
std::int64_t PlacesGivenOut(const sim::WorldState& state) {
    const sim::RoomIndex rooms(state.city);
    sim::StaffOfJobs staff;
    const auto hold = [&](const sim::Robot& robot) {
        if (const auto job = rooms.Find(robot.workspace)) {
            ++staff[sim::JobKey(*job->room, robot.id)];
        }
    };
    std::ranges::for_each(state.robots, hold);
    std::ranges::for_each(state.expected, hold, &sim::Newcomer::robot);
    sim::Openings openings(state, rooms, staff);
    std::int64_t given = 0;
    std::uint32_t without = 0;
    for (std::uint64_t id = state.ids.next; without < 48; ++id) {
        const sim::OpenJobs& open = openings.For(sim::EntityId{id});
        if (open.jobs.empty()) {
            ++without;
            continue;
        }
        without = 0;
        ++given;
        const sim::EntityId job = open.jobs.front();
        openings.Hire(sim::EntityId{id}, job);
    }
    return given;
}

std::int64_t Jobless(const sim::WorldState& state) {
    return std::ranges::count(state.robots, sim::EntityId{}, &sim::Robot::workspace) +
           std::ranges::count(state.expected, sim::EntityId{}, [](const sim::Newcomer& each) { return each.robot.workspace; });
}

// Who has no job from now on.
void LayOff(sim::Robot& robot) {
    robot.workspace = {};
    robot.jobLevel = 0;
    robot.performance = 0;
    robot.commuteAt = sim::kNoCommute;
}

}  // namespace

TEST(ArrivalLimits, ATownTakesAsManyAsItHasRoomFor) {
    for (const std::uint64_t seed : {1, 2, 3}) {
        sim::World world = sim::World::Generate({.seed = seed, .robots = sim::kTownRobots, .settings = sim::TownSettings()});
        world.RunFor(sim::kMinutesPerDay - 1);
        std::int64_t most = 0;
        int replaced = 0;
        int sites = 0;
        for (int night = 0; night < 40; ++night) {
            const std::int64_t room = RoomIn(world.State()).Least();
            ASSERT_EQ(RoomIn(world.State()).jobs, PlacesGivenOut(world.State()) - Jobless(world.State())) << "seed " << seed << " night " << night;
            sites += world.State().projects.empty() ? 0 : 1;
            const std::size_t before = world.State().expected.size();
            const std::size_t robots = world.State().robots.size();
            world.RunFor(1);
            if (world.State().robots.size() != robots) {
                // Somebody was scrapped: the replacement had its bed and job first.
                ++replaced;
                world.RunFor(sim::kMinutesPerDay - 1);
                continue;
            }
            ASSERT_EQ(world.State().expected.size() - before, static_cast<std::size_t>(room)) << "seed " << seed << " night " << night;
            for (const sim::Newcomer& newcomer : world.State().expected) {
                EXPECT_EQ(world.Rooms().Find(newcomer.robot.apartment)->room->apartmentClass, sim::ApartmentClass::Dorm);
            }
            most = std::max(most, room);
            world.RunFor(sim::kMinutesPerDay - 1);
        }
        EXPECT_GT(sites, 5) << "no builders to count";
        EXPECT_GT(most, 20) << "seed " << seed;
        EXPECT_LT(replaced, 20) << "seed " << seed;
        EXPECT_TRUE(sim::ValidateWorldState(world.State()));
    }
}

TEST(ArrivalLimits, TheDaysTrainsAreTheLimit) {
    sim::WorldState state = Roomy();
    state.settings.intercity.trainsPerDay = 1;
    // Most of the city is gone, their beds and jobs are free.
    state.robots.resize(20);
    const sim::NewcomerRoom room = RoomIn(state);
    EXPECT_GT(room.beds, kSeatsPerTrain);
    EXPECT_GT(room.jobs, kSeatsPerTrain);
    EXPECT_EQ(room.seats, kSeatsPerTrain);
    EXPECT_EQ(room.Least(), kSeatsPerTrain);

    // Those who wait for a train have their seat, home and job already.
    sim::Newcomer waiting;
    waiting.robot.apartment = state.robots.back().apartment;
    waiting.robot.workspace = state.robots.back().workspace;
    state.robots.pop_back();
    state.expected.push_back(waiting);
    EXPECT_EQ(RoomIn(state).beds, room.beds);
    EXPECT_EQ(RoomIn(state).jobs, room.jobs);
    EXPECT_EQ(RoomIn(state).seats, kSeatsPerTrain - 1);

    state.settings.intercity.trainsPerDay = 0;
    EXPECT_EQ(RoomIn(state).Least(), 0);
}

TEST(ArrivalLimits, TheJoblessComeFirst) {
    sim::WorldState state = Roomy();
    const std::int64_t jobs = RoomIn(state).jobs;
    ASSERT_GT(jobs, 0);
    // Police stations, crew rooms and City Hall's clerks among them.
    EXPECT_EQ(jobs, PlacesGivenOut(state) - Jobless(state));
    // One who loses a job leaves a place and looks for one. No clerk: the
    // offices have places by the number of robots, which changes below.
    const sim::RoomIndex rooms(state.city);
    int out = 0;
    for (sim::Robot& robot : state.robots) {
        const auto job = rooms.Find(robot.workspace);
        if (job && !sim::IsClerksRoom(job->room->kind) && robot.activity == sim::RobotActivity::Resting && out < 4) {
            LayOff(robot);
            ++out;
        }
    }
    ASSERT_EQ(out, 4);
    EXPECT_EQ(RoomIn(state).jobs, jobs);
    // Without them there would be work for four more.
    std::erase_if(state.robots, [](const sim::Robot& robot) { return !robot.workspace.IsValid(); });
    EXPECT_EQ(RoomIn(state).jobs, jobs + 4);
}

TEST(ArrivalLimits, AFullShiftStopsNobodyElse) {
    sim::WorldState state = Roomy();
    // Those who work in shifts and are at home change to a workplace without.
    std::vector<sim::EntityId> desks;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Workspace) {
                desks.insert(desks.end(), room.capacity - static_cast<std::size_t>(std::ranges::count(state.robots, room.id, &sim::Robot::workspace)), room.id);
            }
        }
    }
    for (sim::Robot& robot : state.robots) {
        const auto job = sim::RoomIndex(state.city).Find(robot.workspace);
        if (job && sim::FindStaffRules(job->room->kind) != nullptr && robot.activity == sim::RobotActivity::Resting && !desks.empty()) {
            LayOff(robot);
            robot.workspace = desks.back();
            desks.pop_back();
        }
    }
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Workspace) {
                room.capacity = std::max<std::uint32_t>(1, static_cast<std::uint32_t>(std::ranges::count(state.robots, room.id, &sim::Robot::workspace)));
            }
        }
    }
    // Newcomers on their way have every place on the shift of the next id.
    const sim::StaffRules slots{.shifts = sim::Openings::kSlots};
    const std::uint32_t full = sim::ShiftSlot(state.ids.Allocate(), slots);
    const auto toShift = [&] {
        while (sim::ShiftSlot(sim::EntityId{state.ids.next}, slots) != full) {
            static_cast<void>(state.ids.Allocate());
        }
    };
    const sim::RoomIndex rooms(state.city);
    sim::StaffOfJobs staff;
    for (const sim::Robot& robot : state.robots) {
        if (const auto job = rooms.Find(robot.workspace)) {
            ++staff[sim::JobKey(*job->room, robot.id)];
        }
    }
    sim::Openings openings(state, rooms, staff);
    for (toShift(); !openings.For(sim::EntityId{state.ids.next}).jobs.empty(); toShift()) {
        const auto homes = sim::HomesTaken(state);
        sim::Newcomer waiting;
        waiting.robot.name = "Waiting";
        waiting.robot.commuteAt = sim::kNoCommute;
        waiting.robot.needs = {.charge = 900, .condition = 900, .social = 900, .fun = 900};
        waiting.robot.daysOff = 3;
        waiting.robot.interests = 3;
        waiting.robot.bank = state.robots.front().bank;
        waiting.robot.id = state.ids.Allocate();
        waiting.robot.workspace = openings.For(waiting.robot.id).jobs.front();
        openings.Hire(waiting.robot.id, waiting.robot.workspace);
        for (const sim::RoomRef& home : rooms.RoomsOfKind(sim::RoomKind::Apartment)) {
            if (!homes.contains(home.room->id.value) && home.room->apartmentClass != sim::ApartmentClass::Dorm) {
                waiting.robot.apartment = home.room->id;
            }
        }
        state.expected.push_back(waiting);
        ASSERT_LT(state.expected.size(), 200U);
    }
    const std::int64_t room = sim::RoomForNewcomers(state, rooms).Least();
    ASSERT_GT(room, 0);

    sim::SeatNewcomers(state, sim::DayNumber(state.tick) + 1);
    const std::size_t before = state.expected.size();
    sim::World world = Load(std::move(state));
    const std::size_t robots = world.State().robots.size();
    world.RunFor(1);
    ASSERT_EQ(world.State().robots.size(), robots);
    EXPECT_EQ(world.State().expected.size() - before, static_cast<std::size_t>(room));
    for (const sim::Newcomer& newcomer : world.State().expected) {
        EXPECT_TRUE(newcomer.robot.workspace.IsValid());
    }
}

TEST(ArrivalLimits, NobodyComesForAJobAResidentWaitsFor) {
    sim::WorldState state = Roomy();
    // Workplaces give no more work than they have staff for.
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Workspace) {
                room.capacity = std::max<std::uint32_t>(1, static_cast<std::uint32_t>(std::ranges::count(state.robots, room.id, &sim::Robot::workspace)));
            }
        }
    }
    // Then they shrink to one place each until more look for work than there is.
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            const auto works = [&room](const sim::Robot& robot) { return robot.workspace == room.id; };
            if (room.kind != sim::RoomKind::Workspace || RoomIn(state).jobs <= 0 ||
                std::ranges::any_of(state.robots, [&](const sim::Robot& robot) {
                    return works(robot) && robot.activity != sim::RobotActivity::Resting;
                })) {
                continue;
            }
            for (sim::Robot& robot : state.robots) {
                if (works(robot)) {
                    LayOff(robot);
                }
            }
            room.capacity = 1;
        }
    }
    const sim::NewcomerRoom room = RoomIn(state);
    ASSERT_LE(room.jobs, 0);
    ASSERT_GT(room.beds, 0);
    ASSERT_GT(room.seats, 0);
    ASSERT_TRUE(state.departed.empty());
    const std::size_t before = state.expected.size();
    sim::World world = Load(std::move(state));
    world.RunFor(1);
    // Only the replacements.
    EXPECT_EQ(world.State().expected.size() - before, world.State().departed.size());
}
