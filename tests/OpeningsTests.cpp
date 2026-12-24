// The lists of open jobs a night's review shares: every robot reads the jobs it
// would find by itself, also while others are hired.
#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "Openings.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

// Who holds which job when only every third robot has kept its own.
sim::StaffOfJobs FewStaff(const sim::World& world) {
    sim::StaffOfJobs staff;
    for (std::size_t n = 0; n < world.State().robots.size(); n += 3) {
        const sim::Robot& robot = world.State().robots[n];
        if (const auto job = world.Rooms().Find(robot.workspace)) {
            ++staff[sim::JobKey(*job->room, robot.id)];
        }
    }
    return staff;
}

// REQ-274
TEST(Openings, EveryRobotReadsTheJobsItWouldFindItself) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 2000});
    const sim::StaffOfJobs staff = FewStaff(world);
    sim::Openings openings(world.State(), world.Rooms(), staff);
    for (std::uint64_t id = 1; id != 400; ++id) {
        const sim::EntityId robot{id};
        const sim::OpenJobs own = sim::FindOpenJobs(world.State(), world.Rooms(), robot, staff);
        const sim::OpenJobs& read = openings.For(robot);
        ASSERT_FALSE(own.jobs.empty());
        EXPECT_EQ(read.jobs, own.jobs) << "robot " << id;
        EXPECT_EQ(read.crewRoom, own.crewRoom) << "robot " << id;
    }
    // Made once for each kind of robot, not once for each robot.
    EXPECT_LE(openings.Made(), sim::Openings::kSlots);
}

// REQ-274
TEST(Openings, AJobThatFillsIsOffEveryList) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 2000});
    sim::StaffOfJobs staff = FewStaff(world);
    sim::Openings openings(world.State(), world.Rooms(), staff);
    sim::Pcg32 random = sim::Pcg32::FromSeed(11, 1);
    std::uint32_t hired = 0;
    for (std::uint64_t id = 5000; id != 7000; ++id) {
        const sim::EntityId robot{id};
        const sim::OpenJobs own = sim::FindOpenJobs(world.State(), world.Rooms(), robot, staff);
        const sim::OpenJobs& read = openings.For(robot);
        ASSERT_EQ(read.jobs, own.jobs) << "robot " << id;
        ASSERT_EQ(read.crewRoom, own.crewRoom) << "robot " << id;
        if (own.jobs.empty()) {
            continue;
        }
        const sim::EntityId job =
            own.crewRoom.IsValid()
                ? own.crewRoom
                : own.jobs[random.UniformInt(0, static_cast<std::uint32_t>(own.jobs.size()) - 1)];
        openings.Hire(robot, job);
        ++staff[sim::JobKey(*world.Rooms().Find(job)->room, robot)];
        ++hired;
    }
    EXPECT_GT(hired, 500U);
    EXPECT_GT(openings.Made(), sim::Openings::kSlots);  // Some job filled.
}

// The crew room a robot is sent to is the first among its jobs.
// REQ-274
TEST(Openings, TheCrewRoomIsTheFirstAmongTheJobs) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 2000});
    bool any = false;
    for (std::uint64_t id = 1; id != 40; ++id) {
        const sim::OpenJobs open =
            sim::FindOpenJobs(world.State(), world.Rooms(), sim::EntityId{id}, {});
        sim::EntityId first;
        for (const sim::EntityId job : open.jobs) {
            if (world.Rooms().Find(job)->room->kind == sim::RoomKind::CrewRoom) {
                first = job;
                break;
            }
        }
        EXPECT_EQ(open.crewRoom, first);
        any = any || first.IsValid();
    }
    EXPECT_TRUE(any);
}

// Whatever kinds of job there will be, their shifts divide the number of lists:
// if this fails, raise `Openings::kSlots` to a multiple of the new number.
// REQ-274
TEST(Openings, EveryKindOfJobFitsTheLists) {
    for (std::uint32_t kind = 0; kind != 256; ++kind) {
        const sim::StaffRules* rules = sim::FindStaffRules(static_cast<sim::RoomKind>(kind));
        if (rules == nullptr) {
            continue;
        }
        EXPECT_EQ(sim::Openings::kSlots % rules->shifts, 0U) << "room kind " << kind;
        for (std::uint64_t id = 1; id != 100; ++id) {
            EXPECT_EQ(sim::ShiftSlot(sim::EntityId{id}, {.shifts = sim::Openings::kSlots}) % rules->shifts,
                      sim::ShiftSlot(sim::EntityId{id}, *rules));
        }
    }
}

}  // namespace
