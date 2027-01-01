// City Hall's clerks: how many there are, their day and their pay.
// REQ-305

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <numeric>
#include <utility>
#include <vector>

#include "CivicOffices.hpp"
#include "Openings.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::World Town(sim::SimSettings settings = sim::TownSettings()) {
    return sim::World::Generate({.seed = 6, .robots = 30, .settings = settings});
}

std::vector<sim::ClerkOffice> Offices(const sim::WorldState& state) {
    return sim::ClerkOffices(state.city, state.settings.civic, state.robots.size());
}

bool IsClerk(const sim::WorldState& state, const sim::Robot& robot) {
    return std::ranges::any_of(Offices(state), [&](const sim::ClerkOffice& office) {
        return office.room->id == robot.workspace;
    });
}

std::size_t Clerks(const sim::WorldState& state) {
    return static_cast<std::size_t>(
        std::ranges::count_if(state.robots, [&](const sim::Robot& robot) { return IsClerk(state, robot); }));
}

const sim::Organization& Government(const sim::WorldState& state) {
    return *std::ranges::find(state.economy.organizations, sim::OrganizationKind::Government,
                              &sim::Organization::kind);
}

void RunTo(sim::World& world, std::uint32_t minuteOfDay) {
    world.RunFor((sim::kMinutesPerDay + minuteOfDay - sim::MinuteOfDay(world.State().tick)) % sim::kMinutesPerDay);
}

TEST(CivicOffices, ThePlacesFollowThePopulationUpToTheDesks) {
    const sim::World world = Town();
    const sim::City& city = world.State().city;
    std::uint64_t desks = 0;
    for (const sim::Room& room : city.FindBuilding(city.centre->cityHall)->rooms) {
        desks += room.capacity;
    }
    ASSERT_GT(desks, 60U);
    const auto places = [&](const sim::CivicSettings& settings, std::size_t population) {
        const std::vector<sim::ClerkOffice> offices = sim::ClerkOffices(city, settings, population);
        bool full = true;
        std::uint64_t sum = 0;
        for (const sim::ClerkOffice& office : offices) {
            EXPECT_TRUE(full || office.places == 0) << "an office opens before the last is full";
            EXPECT_LE(office.places, office.room->capacity);
            full = office.places == office.room->capacity;
            sum += office.places;
        }
        return sum;
    };
    EXPECT_EQ(places({}, 0), 2U);
    EXPECT_EQ(places({}, 299), 2U);
    EXPECT_EQ(places({}, 300), 3U);
    EXPECT_EQ(places({}, 5000), 50U);
    EXPECT_EQ(places({}, 1000000), desks);
    EXPECT_EQ(places({.minClerks = 0}, 99), 0U);
    EXPECT_EQ(places({.robotsPerClerk = 10, .minClerks = 5}, 60), 6U);
    sim::City without = city;
    without.centre.reset();
    EXPECT_TRUE(sim::ClerkOffices(without, {}, 5000).empty());
}

// They come in the morning, sit in their office, and City Hall pays them.
TEST(CivicOffices, ClerksWorkInCityHallAndAreItsToPay) {
    sim::SimSettings settings = sim::TownSettings();
    settings.civic.clerkWage = 130;
    sim::World world = Town(settings);
    ASSERT_EQ(Clerks(world.State()), 2U) << "there from the first day";
    std::int64_t paid = 0;
    bool walked = false;
    bool worked = false;
    for (int day = 0; day < 7; ++day) {
        for (std::uint32_t minute = 7 * 60; minute <= 10 * 60; ++minute) {
            RunTo(world, minute);
            for (const sim::Robot& robot : world.State().robots) {
                if (!IsClerk(world.State(), robot)) {
                    continue;
                }
                walked |= robot.activity == sim::RobotActivity::Walking && robot.destination == robot.workspace;
                if (robot.activity == sim::RobotActivity::Working) {
                    worked = true;
                    EXPECT_EQ(robot.location, robot.workspace);
                    EXPECT_EQ(sim::MinuteOfDay(robot.shiftStartsAt), 8U * 60U);
                    EXPECT_EQ(sim::JobShift(*world.Rooms().Find(robot.workspace), robot.id).wage, 130U);
                }
            }
        }
        RunTo(world, 23 * 60);
        // A town has no police yet: whom else would City Hall pay?
        paid += Government(world.State()).today.wages;
    }
    EXPECT_TRUE(walked);
    EXPECT_TRUE(worked);
    EXPECT_GE(paid, 130 * 5);
    EXPECT_TRUE(sim::ValidateEconomy(world.State()));
}

// More robots, more places: those out of work hear of them as of any job.
TEST(CivicOffices, NewPlacesAreFilledThroughTheOpenings) {
    sim::World world = Town();
    RunTo(world, 23 * 60);
    sim::SimSettings settings = world.Settings();
    settings.civic.minClerks = 12;
    settings.careers.hirePercent = 100;
    world.SetSettings(settings);
    const std::size_t before = Clerks(world.State());
    const sim::WorldState& state = world.State();
    const sim::OpenJobs open = sim::FindOpenJobs(state, world.Rooms(), state.robots.front().id, {});
    EXPECT_TRUE(std::ranges::any_of(Offices(state), [&](const sim::ClerkOffice& office) {
        return std::ranges::find(open.jobs, office.room->id) != open.jobs.end();
    }));
    world.RunFor(5 * sim::kMinutesPerDay);
    EXPECT_GT(Clerks(world.State()), before);
    EXPECT_LE(Clerks(world.State()), 12U);
    EXPECT_TRUE(sim::ValidateWorldState(world.State()));
}

// Robots with a job in the first room of a kind, those on their way to the city too.
std::vector<const sim::Robot*> StaffOf(const sim::World& world, sim::RoomKind kind) {
    const sim::EntityId room = world.Rooms().RoomsOfKind(kind).at(0).room->id;
    std::vector<const sim::Robot*> staff;
    for (const sim::Robot& robot : world.State().robots) {
        if (robot.workspace == room) {
            staff.push_back(&robot);
        }
    }
    for (const sim::Newcomer& newcomer : world.State().expected) {
        if (newcomer.robot.workspace == room) {
            staff.push_back(&newcomer.robot);
        }
    }
    return staff;
}

// REQ-323, REQ-325: with nobody at customs or the courier depot, the next
// robots looking for work go there.
TEST(CivicOffices, CustomsAndCouriersAreStaffedFirst) {
    sim::World world = Town();
    RunTo(world, 23 * 60 + 50);
    sim::WorldState state = world.State();
    state.settings.careers.hirePercent = 100;
    for (sim::Robot& robot : state.robots) {
        if (robot.workspace.IsValid() && robot.activity != sim::RobotActivity::Working && robot.destination != robot.workspace) {
            robot.workspace = {};  // All out of work, and more places than robots.
            robot.jobLevel = 0;
            robot.performance = 0;
            robot.commuteAt = sim::kNoCommute;
        }
    }
    ASSERT_EQ(Clerks(state), 0U);
    auto loaded = sim::World::FromState(std::move(state));
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    ASSERT_TRUE(StaffOf(*loaded, sim::RoomKind::Customs).empty());
    ASSERT_TRUE(StaffOf(*loaded, sim::RoomKind::CourierDepot).empty());
    loaded->RunFor(20);
    EXPECT_EQ(StaffOf(*loaded, sim::RoomKind::Customs).size(), 2U);
    EXPECT_EQ(StaffOf(*loaded, sim::RoomKind::CourierDepot).size(), 2U);
}

// REQ-323, REQ-325: neither is shut two days a week because its robots rest together.
TEST(CivicOffices, CustomsAndCouriersAreNotAllOffTheSameDay) {
    sim::World world = Town();
    RunTo(world, 23 * 60 + 50);
    sim::WorldState state = world.State();
    constexpr std::uint8_t kWeekend = 0b1000001;
    for (sim::Robot& robot : state.robots) {
        robot.daysOff = kWeekend;
    }
    auto loaded = sim::World::FromState(std::move(state));
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    loaded->RunFor(20);
    for (const sim::RoomKind kind : {sim::RoomKind::Customs, sim::RoomKind::CourierDepot}) {
        const std::vector<const sim::Robot*> staff = StaffOf(*loaded, kind);
        EXPECT_GE(staff.size(), 2U);
        std::uint32_t allOff = 0b1111111;
        for (const sim::Robot* robot : staff) {
            allOff &= robot->daysOff;
        }
        EXPECT_EQ(allOff, 0U);
    }
    EXPECT_TRUE(sim::ValidateWorldState(loaded->State()));
}

// REQ-305: a place closes at night, but not under a robot that is in it.
TEST(CivicOffices, PlacesAboveTheNeedCloseWithoutARobotInThem) {
    sim::World world = Town();
    RunTo(world, 23 * 60 + 50);
    sim::WorldState state = world.State();
    state.settings.civic.minClerks = 0;
    state.settings.civic.clerkWage = 140;
    ASSERT_EQ(Clerks(state), 2U);
    sim::EntityId late;
    for (sim::Robot& robot : state.robots) {
        if (IsClerk(state, robot) && !late.IsValid() && robot.activity == sim::RobotActivity::Resting) {
            late = robot.id;
            robot.activity = sim::RobotActivity::Working;
            robot.location = robot.workspace;
            robot.shiftStartsAt = state.tick - (7 * sim::kMinutesPerHour);
            robot.nextActionAt = state.tick + sim::kMinutesPerHour;
        }
    }
    auto loaded = sim::World::FromState(std::move(state));
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    loaded->RunFor(20);
    const sim::City& city = loaded->State().city;
    EXPECT_EQ(city.FindBuilding(city.centre->cityHall)->shift.wage, 140U);
    EXPECT_GT(loaded->CityVersion(), 0U) << "the view would show the old pay";
    EXPECT_EQ(Clerks(loaded->State()), 1U);
    EXPECT_TRUE(IsClerk(loaded->State(), *loaded->FindRobot(late)));
    loaded->RunFor(sim::kMinutesPerDay);
    EXPECT_EQ(Clerks(loaded->State()), 0U);
    EXPECT_TRUE(sim::ValidateWorldState(loaded->State()));
}

}  // namespace
